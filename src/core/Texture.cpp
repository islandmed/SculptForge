// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Texture.h"
#include "core/HardwareProfile.h"
#include "core/LayerStack.h"
#include "core/MeshMaps.h"
#include "core/MemoryGuard.h"
#include "core/AtomicRef.h"
#include "core/Parallel.h"

#include "core/ThreadPool.h"

#include "core/Undo.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <limits>
#include <chrono>
#include <cstdio>
#include <thread>

namespace sf {

namespace {

// --- Colour conversion: 8-bit sRGB <-> linear float through tables ---

struct ColorTables {
    std::array<float, 256> toLinear;
    static constexpr int kSteps = 4096;
    std::array<float, kSteps + 1> toSrgb; // linear 0..1 -> sRGB 0..1
    ColorTables() {
        for (int i = 0; i < 256; ++i) {
            const float x = float(i) / 255.0f;
            toLinear[size_t(i)] = x <= 0.04045f ? x / 12.92f : std::pow((x + 0.055f) / 1.055f, 2.4f);
        }
        for (int i = 0; i <= kSteps; ++i) {
            const float x = float(i) / kSteps;
            toSrgb[size_t(i)] = x <= 0.0031308f ? x * 12.92f : 1.055f * std::pow(x, 1.0f / 2.4f) - 0.055f;
        }
    }
};
const ColorTables& tables() {
    static const ColorTables t;
    return t;
}
inline float linearOf(uint8_t c) { return tables().toLinear[c]; }
inline uint8_t srgb8(float linear) {
    const float x = std::clamp(linear, 0.0f, 1.0f) * float(ColorTables::kSteps);
    const int i = std::min(int(x), ColorTables::kSteps - 1);
    const float f = x - float(i);
    const auto& t = tables().toSrgb;
    return uint8_t(std::lround((t[size_t(i)] + (t[size_t(i) + 1] - t[size_t(i)]) * f) * 255.0f));
}
inline uint8_t unit8(float x) { return uint8_t(std::lround(std::clamp(x, 0.0f, 1.0f) * 255.0f)); }
inline glm::vec3 linearRgb(const uint8_t* p) { return {linearOf(p[0]), linearOf(p[1]), linearOf(p[2])}; }
inline void putLinear(uint8_t* p, const glm::vec3& c) {
    p[0] = srgb8(c.x);
    p[1] = srgb8(c.y);
    p[2] = srgb8(c.z);
}

// Runs fn(begin, end) over rows [0, n) on several threads for big jobs.
template <class Fn>
void parallelRows(int n, size_t work, Fn fn) {
    const int threads = work < 500000 ? 1 : parallelThreads();
    if (threads <= 1 || n < 2) {
        fn(0, n);
        return;
    }
    std::vector<std::thread> pool;
    const int chunk = (n + threads - 1) / threads;
    for (int t = 0; t < threads; ++t) {
        const int b = t * chunk, e = std::min(n, b + chunk);
        if (b < e) pool.emplace_back([=] { fn(b, e); });
    }
    for (auto& th : pool) th.join();
}

std::atomic<uint64_t> gTextureSerial{1};
std::atomic<uint32_t> gTextureLayerId{1};

// --- Fixed-point triangle setup (1/256 texel) shared by the rasteriser, the gutter and the brush ---

constexpr int64_t kSub = 256;

struct TriSetup {
    glm::i64vec2 p[3];
    int order[3] = {0, 1, 2}; // p[i] is corner order[i] of the caller's triangle
    int64_t area = 0;         // twice the area, > 0 (counter-clockwise after setup)
    bool topLeft[3] = {};     // edge opposite p[i] (p[i+1] -> p[i+2]) owns texels exactly on it
    glm::vec2 t[3];           // corners in texel units (float), caller order
    bool valid = false;

    TriSetup(const glm::vec2& uv0, const glm::vec2& uv1, const glm::vec2& uv2, int w, int h) {
        const glm::vec2 uv[3] = {uv0, uv1, uv2};
        for (int i = 0; i < 3; ++i) {
            if (!std::isfinite(uv[i].x) || !std::isfinite(uv[i].y)) return;
            t[i] = glm::vec2(uv[i].x * float(w), uv[i].y * float(h));
            // Clamp far-out UVs so the fixed-point maths can't overflow (they rasterise outside the texture anyway).
            const double x = std::clamp(double(uv[i].x), -4.0, 5.0) * w * kSub, y = std::clamp(double(uv[i].y), -4.0, 5.0) * h * kSub;
            p[i] = glm::i64vec2(std::llround(x), std::llround(y));
        }
        area = (p[1].x - p[0].x) * (p[2].y - p[0].y) - (p[1].y - p[0].y) * (p[2].x - p[0].x);
        if (area == 0) return;
        if (area < 0) {
            std::swap(p[1], p[2]);
            std::swap(order[1], order[2]);
            area = -area;
        }
        for (int i = 0; i < 3; ++i) {
            const glm::i64vec2 a = p[(i + 1) % 3], b = p[(i + 2) % 3];
            const int64_t dx = b.x - a.x, dy = b.y - a.y;
            topLeft[i] = dy < 0 || (dy == 0 && dx < 0);
        }
        valid = true;
    }
    // Edge function of the edge opposite corner i at fixed-point point (X, Y): > 0 inside.
    int64_t edge(int i, int64_t X, int64_t Y) const {
        const glm::i64vec2 a = p[(i + 1) % 3], b = p[(i + 2) % 3];
        return (b.x - a.x) * (Y - a.y) - (b.y - a.y) * (X - a.x);
    }
    // Texel range covering the corners, grown by `pad` texels and clipped to [0, w) x [0, h).
    void bounds(int w, int h, int pad, int& x0, int& y0, int& x1, int& y1) const {
        const float minX = std::min({t[0].x, t[1].x, t[2].x}), maxX = std::max({t[0].x, t[1].x, t[2].x});
        const float minY = std::min({t[0].y, t[1].y, t[2].y}), maxY = std::max({t[0].y, t[1].y, t[2].y});
        x0 = std::max(0, int(std::floor(minX - 0.5f)) - pad);
        y0 = std::max(0, int(std::floor(minY - 0.5f)) - pad);
        x1 = std::min(w - 1, int(std::ceil(maxX - 0.5f)) + pad);
        y1 = std::min(h - 1, int(std::ceil(maxY - 0.5f)) + pad);
    }
};

// Closest point of triangle (a, b, c) to p in 2D, as barycentric weights (Ericson, Real-Time Collision Detection).
glm::vec3 closestBarycentric(const glm::vec2& p, const glm::vec2& a, const glm::vec2& b, const glm::vec2& c) {
    const glm::vec2 ab = b - a, ac = c - a, ap = p - a;
    const float d1 = glm::dot(ab, ap), d2 = glm::dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) return {1, 0, 0};
    const glm::vec2 bp = p - b;
    const float d3 = glm::dot(ab, bp), d4 = glm::dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) return {0, 1, 0};
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        const float v = d1 / (d1 - d3);
        return {1 - v, v, 0};
    }
    const glm::vec2 cp = p - c;
    const float d5 = glm::dot(ab, cp), d6 = glm::dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) return {0, 0, 1};
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        const float w = d2 / (d2 - d6);
        return {1 - w, 0, w};
    }
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
        const float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        return {0, 1 - w, w};
    }
    const float denom = 1.0f / (va + vb + vc);
    const float v = vb * denom, w = vc * denom;
    return {1 - v - w, v, w};
}

// Visits the texels of one UV triangle inside [cx0, cx1] x [cy0, cy1]: fn(x, y, bary, inside). Inside texels
// follow the exact top-left rule; with pad > 0 the texels within `pad` texels of the triangle that no UV
// triangle covers (tex->coverage) are visited too, with the barycentrics of the nearest triangle point.
template <class Fn>
void visitTriangle(const TriSetup& s, int w, int h, int pad, const PaintTexture* cover, int cx0, int cy0, int cx1, int cy1,
                   Fn&& fn) {
    if (!s.valid) return;
    int x0, y0, x1, y1;
    s.bounds(w, h, pad, x0, y0, x1, y1);
    x0 = std::max(x0, cx0);
    y0 = std::max(y0, cy0);
    x1 = std::min(x1, cx1);
    y1 = std::min(y1, cy1);
    if (x0 > x1 || y0 > y1) return;
    const double inv = 1.0 / double(s.area);
    const float pad2 = float(pad) * float(pad);
    for (int y = y0; y <= y1; ++y) {
        const int64_t Y = int64_t(y) * kSub + kSub / 2;
        for (int x = x0; x <= x1; ++x) {
            const int64_t X = int64_t(x) * kSub + kSub / 2;
            int64_t e[3];
            bool inside = true;
            for (int i = 0; i < 3 && inside; ++i) {
                e[i] = s.edge(i, X, Y);
                inside = e[i] > 0 || (e[i] == 0 && s.topLeft[i]);
            }
            if (inside) {
                float b[3];
                for (int i = 0; i < 3; ++i) b[s.order[i]] = float(double(s.edge(i, X, Y)) * inv);
                fn(x, y, glm::vec3(b[0], b[1], b[2]), true);
                continue;
            }
            if (pad <= 0 || (cover && cover->covered(x, y))) continue;
            const glm::vec2 c(float(x) + 0.5f, float(y) + 0.5f);
            const glm::vec3 b = closestBarycentric(c, s.t[0], s.t[1], s.t[2]);
            const glm::vec2 q = s.t[0] * b.x + s.t[1] * b.y + s.t[2] * b.z;
            const glm::vec2 d = q - c;
            if (glm::dot(d, d) > pad2) continue;
            fn(x, y, b, false);
        }
    }
}

uint64_t uvFingerprint(const Mesh& m) {
    uint64_t h = 1469598103934665603ull ^ (uint64_t(m.uvs.size()) * 0x9E3779B97F4A7C15ull);
    if (m.uvs.empty()) return h | 1;
    const size_t n = m.uvs.size(), step = std::max<size_t>(1, n / 4096);
    for (size_t i = 0; i < n; i += step) {
        uint32_t bits[2];
        std::memcpy(bits, &m.uvs[i], sizeof bits);
        h = (h ^ bits[0]) * 1099511628211ull;
        h = (h ^ bits[1]) * 1099511628211ull;
    }
    return h | 1; // never 0 ("no coverage")
}

bool validTexLayer(const PaintTexture& t, int layer) { return layer >= -1 && layer < int(t.layers.size()); }

void ensureStack(PaintTexture& t) {
    if (!t.layers.empty()) return;
    t.base = t.pixels;
    t.activeLayer = -1;
}

void dropStackIfEmpty(PaintTexture& t) {
    if (!t.layers.empty()) return;
    if (t.base.size() == t.pixels.size()) t.pixels = t.base;
    std::vector<uint8_t>().swap(t.base);
    t.activeLayer = -1;
    syncLayerChannels(t); // drops the channel composites
    t.markAllDirty();
}

static_assert(kTileImageTile == kTextureTile, "material channel tiles line up with the texture's undo tiles");

// Writes paint of weight `w` into one texel of a material channel (n components of `bits`), starting from
// `orig`: Base mixes towards `val` (erase: towards the channel's default); a layer paints "source over" onto its
// coverage (component n), erase lowers the coverage. Normals are renormalised.
inline void paintChannelTexel(uint8_t* dst, const uint8_t* orig, int n, int bits, bool layer, const float* val,
                              const float* def, float w, bool erase, bool normal) {
    const int m = layer ? n + 1 : n;
    float o[5], v[5];
    if (bits == 16) {
        for (int k = 0; k < m; ++k) {
            uint16_t u;
            std::memcpy(&u, orig + k * 2, 2);
            o[k] = float(u) * (1.0f / 65535.0f);
        }
    } else {
        for (int k = 0; k < m; ++k) o[k] = float(orig[k]) * (1.0f / 255.0f);
    }
    if (!layer) {
        const float* to = erase ? def : val;
        for (int k = 0; k < n; ++k) v[k] = o[k] + (to[k] - o[k]) * w;
    } else if (erase) {
        for (int k = 0; k < n; ++k) v[k] = o[k];
        v[n] = o[n] * (1.0f - w);
    } else {
        const float a = o[n], na = a + w * (1.0f - a);
        for (int k = 0; k < n; ++k) v[k] = na > 0.0f ? (o[k] * (a * (1.0f - w)) + val[k] * w) / na : val[k];
        v[n] = na;
    }
    if (normal && n == 3) {
        glm::vec3 d(v[0] * 2.0f - 1.0f, v[1] * 2.0f - 1.0f, v[2] * 2.0f - 1.0f);
        const float len = glm::length(d);
        d = len > 1e-6f ? d / len : glm::vec3(0, 0, 1);
        v[0] = d.x * 0.5f + 0.5f, v[1] = d.y * 0.5f + 0.5f, v[2] = d.z * 0.5f + 0.5f;
    }
    if (bits == 16) {
        for (int k = 0; k < m; ++k) {
            const uint16_t u = uint16_t(std::clamp(v[k], 0.0f, 1.0f) * 65535.0f + 0.5f);
            std::memcpy(dst + k * 2, &u, 2);
        }
    } else {
        for (int k = 0; k < m; ++k) dst[k] = uint8_t(std::clamp(v[k], 0.0f, 1.0f) * 255.0f + 0.5f);
    }
}

// A layer channel image made from a Base channel image (opaque coverage), for duplicating Base.
TileImage layerImageFromBase(const TileImage& base) {
    TileImage out;
    if (!base.valid()) return out;
    const int n = base.components(), bits = base.bits();
    std::array<uint16_t, 4> fill = base.fill();
    if (n < 4) fill[size_t(n)] = bits == 16 ? 65535 : 255;
    out.reset(base.width(), base.height(), n + 1, bits, fill);
    for (size_t ti = 0; ti < base.tileCount(); ++ti) {
        const TileImage::Tile* t = base.tile(ti);
        if (!t) continue; // stays the opaque fill
        const int x0 = int(ti % size_t(base.tilesX())) * kTileImageTile, y0 = int(ti / size_t(base.tilesX())) * kTileImageTile;
        for (int y = y0; y < std::min(y0 + kTileImageTile, base.height()); ++y)
            for (int x = x0; x < std::min(x0 + kTileImageTile, base.width()); ++x) {
                float v[5] = {0, 0, 0, 0, 0};
                base.values(x, y, v);
                v[n] = 1.0f;
                out.setValues(x, y, v);
            }
        out.compactTile(ti);
    }
    return out;
}

// A layer channel merged onto a Base channel image (the lowest layer merging down).
void mergeChannelIntoBase(TileImage& base, const TileImage& layer, float opacity, uint8_t blend, bool normal) {
    if (!base.valid() || !layer.valid()) return;
    const int n = base.components();
    for (size_t ti = 0; ti < layer.tileCount(); ++ti) {
        if (!layer.tile(ti)) continue;
        const int x0 = int(ti % size_t(layer.tilesX())) * kTileImageTile, y0 = int(ti / size_t(layer.tilesX())) * kTileImageTile;
        for (int y = y0; y < std::min(y0 + kTileImageTile, base.height()); ++y)
            for (int x = x0; x < std::min(x0 + kTileImageTile, base.width()); ++x) {
                float v[4] = {0, 0, 0, 0}, s[5] = {0, 0, 0, 0, 0};
                base.values(x, y, v);
                layer.values(x, y, s);
                const float a = std::min(s[n] * opacity, 1.0f);
                if (a <= 0.0f) continue;
                if (normal && n == 3) {
                    const glm::vec3 b = glm::normalize(decodeNormal(v[0], v[1], v[2]) + glm::vec3(0, 0, 1e-6f));
                    const glm::vec3 d = glm::normalize(decodeNormal(s[0], s[1], s[2]) + glm::vec3(0, 0, 1e-6f));
                    const glm::vec3 r = blend == kBlendNormalCombine ? normalCombine(b, d) : d;
                    const glm::vec3 mixed = glm::normalize(b * (1.0f - a) + r * a + glm::vec3(0, 0, 1e-6f));
                    v[0] = mixed.x * 0.5f + 0.5f, v[1] = mixed.y * 0.5f + 0.5f, v[2] = mixed.z * 0.5f + 0.5f;
                } else {
                    const BlendMode mode = blend < kBlendModeCount ? BlendMode(blend) : BlendMode::Normal;
                    const glm::vec3 bc = n == 1 ? glm::vec3(v[0]) : glm::vec3(v[0], v[1], v[2]);
                    const glm::vec3 sc = n == 1 ? glm::vec3(s[0]) : glm::vec3(s[0], s[1], s[2]);
                    const glm::vec3 o = glm::mix(bc, glm::clamp(blendColors(mode, bc, sc), 0.0f, 1.0f), a);
                    for (int k = 0; k < n; ++k) v[k] = o[k];
                }
                base.setValues(x, y, v);
            }
        base.compactTile(ti);
    }
}

// A layer channel merged into the layer channel below it (keeping coverage, as the colour merge does).
void mergeChannelIntoLayer(TileImage& low, float lowOpacity, const TileImage& up, float upOpacity, uint8_t blend, bool normal) {
    if (!low.valid() || !up.valid()) return;
    const int n = low.components() - 1;
    for (size_t ti = 0; ti < low.tileCount(); ++ti) {
        if (!up.tile(ti) && (!low.tile(ti) || lowOpacity == 1.0f)) continue;
        const int x0 = int(ti % size_t(low.tilesX())) * kTileImageTile, y0 = int(ti / size_t(low.tilesX())) * kTileImageTile;
        for (int y = y0; y < std::min(y0 + kTileImageTile, low.height()); ++y)
            for (int x = x0; x < std::min(x0 + kTileImageTile, low.width()); ++x) {
                float d[5] = {0, 0, 0, 0, 0}, s[5] = {0, 0, 0, 0, 0};
                low.values(x, y, d);
                up.values(x, y, s);
                const float ab = std::min(d[n] * lowOpacity, 1.0f), as = std::min(s[n] * upOpacity, 1.0f);
                if (as <= 0.0f) {
                    if (lowOpacity != 1.0f) {
                        d[n] = ab;
                        low.setValues(x, y, d);
                    }
                    continue;
                }
                const float ao = as + ab * (1.0f - as);
                float mixed[3];
                if (normal && n == 3) {
                    const glm::vec3 b = glm::normalize(decodeNormal(d[0], d[1], d[2]) + glm::vec3(0, 0, 1e-6f));
                    const glm::vec3 t = glm::normalize(decodeNormal(s[0], s[1], s[2]) + glm::vec3(0, 0, 1e-6f));
                    const glm::vec3 r = blend == kBlendNormalCombine ? normalCombine(b, t) : t;
                    mixed[0] = r.x * 0.5f + 0.5f, mixed[1] = r.y * 0.5f + 0.5f, mixed[2] = r.z * 0.5f + 0.5f;
                } else {
                    const BlendMode mode = blend < kBlendModeCount ? BlendMode(blend) : BlendMode::Normal;
                    const glm::vec3 bc = n == 1 ? glm::vec3(d[0]) : glm::vec3(d[0], d[1], d[2]);
                    const glm::vec3 sc = n == 1 ? glm::vec3(s[0]) : glm::vec3(s[0], s[1], s[2]);
                    const glm::vec3 o = glm::clamp(blendColors(mode, bc, sc), 0.0f, 1.0f);
                    mixed[0] = o.x, mixed[1] = o.y, mixed[2] = o.z;
                }
                for (int k = 0; k < n; ++k) d[k] = (as * (1.0f - ab) * s[k] + as * ab * mixed[k] + (1.0f - as) * ab * d[k]) / ao;
                d[n] = ao;
                low.setValues(x, y, d);
            }
        low.compactTile(ti);
    }
}

// One texel of the composite: Base and the visible layers in display (sRGB) space, as compositePaintVertex.
inline void compositeTexel(const PaintTexture& t, size_t i, uint8_t* out) {
    const uint8_t* b = &t.base[i * 4];
    glm::vec3 c(0.0f);
    bool blended = false;
    for (const TextureLayer& l : t.layers) {
        if (!l.visible || !l.channels[0].enabled) continue; // channels[BaseColor]: the layer shows its colour
        const uint8_t* s = &l.rgba[i * 4];
        const float a = std::min(float(s[3]) / 255.0f * l.opacity, 1.0f);
        if (a <= 0.0f) continue;
        if (!blended) c = glm::vec3(b[0], b[1], b[2]) / 255.0f;
        blended = true;
        const glm::vec3 src = glm::vec3(s[0], s[1], s[2]) / 255.0f;
        c = glm::mix(c, glm::clamp(blendColors(l.blend, c, src), 0.0f, 1.0f), a);
    }
    if (!blended) {
        out[0] = b[0], out[1] = b[1], out[2] = b[2];
    } else {
        out[0] = unit8(c.x), out[1] = unit8(c.y), out[2] = unit8(c.z);
    }
    out[3] = 255;
}

// Writes paint of weight `w` into texel `px` of the target (Base / plain when `layer` < 0), starting from `orig`.
inline void paintTexel(uint8_t* px, const uint8_t* orig, bool layer, const glm::vec3& paint, float w, bool erase,
                       BlendMode mode = BlendMode::Normal) {
    // The brush's blend mode works against what the texel held when the stroke began (as paintVertex does).
    const glm::vec3 color =
        erase || mode == BlendMode::Normal ? paint : blendedPaintColor(mode, linearRgb(orig), layer ? float(orig[3]) / 255.0f : 1.0f, paint);
    if (!layer) {
        putLinear(px, glm::mix(linearRgb(orig), erase ? glm::vec3(1.0f) : color, w));
        px[3] = 255;
        return;
    }
    const float a = float(orig[3]) / 255.0f;
    if (erase) {
        std::memcpy(px, orig, 3);
        px[3] = unit8(a * (1.0f - w));
        return;
    }
    // "Source over" onto the layer's own coverage (as paintVertex).
    const float na = a + w * (1.0f - a);
    putLinear(px, na > 0.0f ? (linearRgb(orig) * (a * (1.0f - w)) + color * w) / na : color);
    px[3] = unit8(na);
}


// --- Packed tiles for undo (PackedTexels in core/Undo.h) ---

int tileCount(int size) { return (size + kTextureTile - 1) / kTextureTile; }

// Appends a cw x ch tile whose rows start `stride` bytes apart: one RGBA value when every texel is the same.
void appendTile(PackedTexels& p, const uint8_t* src, size_t stride, int cw, int ch) {
    bool uniform = true;
    for (int y = 0; y < ch && uniform; ++y) {
        const uint8_t* row = src + size_t(y) * stride;
        for (int x = 0; x < cw; ++x)
            if (std::memcmp(row + size_t(x) * 4, src, 4) != 0) {
                uniform = false;
                break;
            }
    }
    if (cw > 0 && ch > 0) {
        if (uniform) {
            p.data.insert(p.data.end(), src, src + 4);
        } else {
            for (int y = 0; y < ch; ++y)
                p.data.insert(p.data.end(), src + size_t(y) * stride, src + size_t(y) * stride + size_t(cw) * 4);
        }
    }
    p.offsets.push_back(uint32_t(p.data.size()));
}

// Writes tile i of `p` (cw x ch texels) to `dst` (rows `stride` bytes apart).
void writeTile(const PackedTexels& p, size_t i, uint8_t* dst, size_t stride, int cw, int ch) {
    const uint8_t* src = &p.data[p.offsets[i]];
    const size_t n = p.offsets[i + 1] - p.offsets[i];
    for (int y = 0; y < ch; ++y) {
        uint8_t* row = dst + size_t(y) * stride;
        if (n == 4) {
            for (int x = 0; x < cw; ++x) std::memcpy(row + size_t(x) * 4, src, 4);
        } else if (n == size_t(cw) * size_t(ch) * 4) {
            std::memcpy(row, src + size_t(y) * size_t(cw) * 4, size_t(cw) * 4);
        }
    }
}

// The texel arrays of a texture: Base (or the plain texture) first, then the layers, then the layers' painted
// masks (Fill layers; empty for paint layers).
size_t planeCount(const PaintTexture& t) { return 1 + 2 * t.layers.size(); }
const std::vector<uint8_t>& plane(const PaintTexture& t, size_t i) {
    if (i == 0) return t.layers.empty() ? t.pixels : t.base;
    return i <= t.layers.size() ? t.layers[i - 1].rgba : t.layers[i - 1 - t.layers.size()].mask;
}
uint32_t planeId(const PaintTexture& t, size_t i) {
    if (i == 0) return 0;
    return i <= t.layers.size() ? t.layers[i - 1].id : t.layers[i - 1 - t.layers.size()].id | 0x80000000u;
}
// The array of `ref` with the same id and size as array `i` of `t`, or null.
const std::vector<uint8_t>* matchingPlane(const PaintTexture& t, size_t i, const PaintTexture* ref) {
    if (!ref || ref->width != t.width || ref->height != t.height) return nullptr;
    for (size_t j = 0; j < planeCount(*ref); ++j)
        if (planeId(*ref, j) == planeId(t, i)) {
            const std::vector<uint8_t>& r = plane(*ref, j);
            return r.size() == t.texelCount() * 4 ? &r : nullptr;
        }
    return nullptr;
}

// `maps` are the Mesh Maps Fill layer `l` of a `width` x `height` texture was evaluated from, as far as its mask
// reads them.
bool fillMapsFit(const MeshMapSet* maps, int width, int height, const TextureLayer& l) {
    const uint32_t need = l.fill->mapsNeeded();
    return !need || (maps && l.fillUvKey && maps->uvKey == l.fillUvKey && maps->width == width && maps->height == height &&
                     (maps->kinds & need) == need);
}

// A Fill layer whose colour and channel images applying an undo step can compute again (from its settings,
// painted mask and the Mesh Maps), so the step doesn't keep them.
bool recomputable(const TextureLayer& l, const PaintTexture& t) {
    return l.fill && !l.fillEdited && fillMapsFit(t.meshMaps.get(), t.width, t.height, l);
}

// `t` without its texels (size, settings, layer names...), plus in `planes` the tiles of each of its arrays
// that differ from the matching array of `ref` (all tiles where there is none). Null for no texture.
std::shared_ptr<PaintTexture> packTexture(const PaintTexture* t, const PaintTexture* ref, std::vector<PackedTexels>& planes) {
    planes.clear();
    if (!t) return nullptr;
    auto shell = std::make_shared<PaintTexture>();
    shell->width = t->width;
    shell->height = t->height;
    shell->activeLayer = t->activeLayer;
    shell->channels = t->channels; // material channels: copy-on-write tiles, shared until either side edits them
    shell->heightNormalStrength = t->heightNormalStrength;
    shell->ignoreVertexColor = t->ignoreVertexColor;
    for (ChannelPlane& c : shell->channels) c.composite.clear(); // (composited again)
    shell->layers.reserve(t->layers.size());
    for (const TextureLayer& l : t->layers) {
        TextureLayer s;
        s.id = l.id;
        s.name = l.name;
        s.opacity = l.opacity;
        s.blend = l.blend;
        s.visible = l.visible;
        s.locked = l.locked;
        s.channels = l.channels;
        s.fill = l.fill;
        s.fillEdited = l.fillEdited;
        s.fillUvKey = l.fillUvKey;
        if (recomputable(l, *t))
            for (LayerChannel& c : s.channels) c.image.clear();
        shell->layers.push_back(std::move(s));
    }
    // The step holds Mesh Maps only where `ref`'s, which stay, don't give the dropped Fill texels again: with live
    // maps every bake is a new set.
    const MeshMapSet* stay = ref && ref->meshMaps && ref->width == t->width && ref->height == t->height ? ref->meshMaps.get() : nullptr;
    bool keepMaps = t->meshMaps && (!stay || stay->uvKey != t->meshMaps->uvKey);
    for (const TextureLayer& l : t->layers)
        if (recomputable(l, *t) && !fillMapsFit(stay, t->width, t->height, l)) keepMaps = true;
    if (keepMaps) shell->meshMaps = t->meshMaps;
    const int tilesX = tileCount(t->width), tilesY = tileCount(t->height);
    const size_t stride = size_t(t->width) * 4;
    planes.resize(planeCount(*t));
    for (size_t i = 0; i < planes.size(); ++i) {
        PackedTexels& p = planes[i];
        p.id = planeId(*t, i);
        p.offsets.push_back(0);
        const std::vector<uint8_t>& src = plane(*t, i);
        const size_t nl = t->layers.size();
        if (src.size() != t->texelCount() * 4 || (i >= 1 && i <= nl && recomputable(t->layers[i - 1], *t))) {
            p.absent = true;
            continue;
        }
        const std::vector<uint8_t>* r = matchingPlane(*t, i, ref);
        for (int ty = 0; ty < tilesY; ++ty)
            for (int tx = 0; tx < tilesX; ++tx) {
                const int cw = std::min(kTextureTile, t->width - tx * kTextureTile), ch = std::min(kTextureTile, t->height - ty * kTextureTile);
                const size_t at = size_t(ty) * kTextureTile * stride + size_t(tx) * kTextureTile * 4;
                if (r) {
                    bool same = true;
                    for (int y = 0; y < ch && same; ++y)
                        same = std::memcmp(&src[at + size_t(y) * stride], &(*r)[at + size_t(y) * stride], size_t(cw) * 4) == 0;
                    if (same) continue;
                }
                p.tiles.push_back(uint32_t(ty * tilesX + tx));
                appendTile(p, &src[at], stride, cw, ch);
            }
    }
    return shell;
}

// The Fill layer's colour and channels, which the step didn't keep: copied from `ref` when nothing they come
// from changed, else evaluated again (never baking Mesh Maps: the step kept the ones it needs).
void restoreFillLayer(const Mesh& mesh, PaintTexture& t, size_t k, const PaintTexture* ref, const PackedTexels& maskPlane) {
    TextureLayer& l = t.layers[k];
    if (ref && ref->width == t.width && ref->height == t.height && enabledChannelMask(*ref) == enabledChannelMask(t))
        for (const TextureLayer& r : ref->layers) {
            if (r.id != l.id || r.fill != l.fill || r.fillEdited || r.fillUvKey != l.fillUvKey || r.rgba.size() != t.texelCount() * 4) continue;
            const bool sameMask = maskPlane.absent ? r.mask.empty() : maskPlane.tiles.empty() && !r.mask.empty();
            if (!sameMask) continue;
            l.rgba = r.rgba;
            for (int c = 1; c < kChannelCount; ++c) l.channels[size_t(c)].image = r.channels[size_t(c)].image;
            return;
        }
    const LayerChannels settings = l.channels;
    evaluateFillLayer(mesh, t, int(k));
    for (int c = 0; c < kChannelCount; ++c) l.channels[size_t(c)].enabled = settings[size_t(c)].enabled;
}

// The texture packTexture(t, ref) described, rebuilt from `shell`, `planes` and the same `ref`.
std::shared_ptr<PaintTexture> unpackTexture(const Mesh& mesh, const PaintTexture& shell, const std::vector<PackedTexels>& planes,
                                            const PaintTexture* ref) {
    auto t = std::make_shared<PaintTexture>();
    t->width = shell.width;
    t->height = shell.height;
    t->serial = gTextureSerial++;
    t->activeLayer = shell.activeLayer;
    t->channels = shell.channels;
    t->heightNormalStrength = shell.heightNormalStrength;
    t->ignoreVertexColor = shell.ignoreVertexColor;
    // The newest maps, if they fit the UVs now back, else the step's own.
    const bool newer = ref && ref->meshMaps && ref->width == shell.width && ref->height == shell.height &&
                       ref->meshMaps->uvKey == meshUvFingerprint(mesh);
    t->meshMaps = newer ? ref->meshMaps : shell.meshMaps;
    t->layers = shell.layers;
    const size_t n = t->texelCount() * 4, stride = size_t(t->width) * 4;
    const int tilesX = tileCount(t->width);
    for (size_t i = 0; i < planeCount(*t) && i < planes.size(); ++i) {
        const size_t nl = t->layers.size();
        const bool maskPlane = i > nl;
        if (maskPlane && !t->layers[i - 1 - nl].fill) continue; // (paint layers have no mask)
        if (planes[i].absent) continue;
        std::vector<uint8_t>& dst = i == 0 ? (t->layers.empty() ? t->pixels : t->base)
                                           : maskPlane ? t->layers[i - 1 - nl].mask : t->layers[i - 1].rgba;
        if (const std::vector<uint8_t>* r = matchingPlane(shell, i, ref); r && r->size() == n) dst = *r;
        else dst.assign(n, 255);
        const PackedTexels& p = planes[i];
        for (size_t k = 0; k < p.tiles.size(); ++k) {
            const int tx = int(p.tiles[k] % uint32_t(tilesX)) * kTextureTile, ty = int(p.tiles[k] / uint32_t(tilesX)) * kTextureTile;
            const int cw = std::min(kTextureTile, t->width - tx), ch = std::min(kTextureTile, t->height - ty);
            if (cw > 0 && ch > 0) writeTile(p, k, &dst[size_t(ty) * stride + size_t(tx) * 4], stride, cw, ch);
        }
    }
    if (ref && ref->width == t->width && ref->height == t->height) { // same UVs: the coverage still holds
        t->coverage = ref->coverage;
        t->coverageUvs = ref->coverageUvs;
    }
    const size_t nl = t->layers.size();
    for (size_t k = 0; k < nl && planes.size() == 1 + 2 * nl; ++k)
        if (t->layers[k].fill && planes[1 + k].absent) {
            const std::shared_ptr<const MeshMapSet> maps = t->meshMaps;
            if (!fillMapsFit(maps.get(), t->width, t->height, t->layers[k])) t->meshMaps = shell.meshMaps;
            restoreFillLayer(mesh, *t, k, ref, planes[1 + nl + k]);
            t->meshMaps = maps;
        }
    if (!t->layers.empty()) {
        t->pixels.resize(n);
        compositeTextureAll(*t);
    }
    t->markAllDirty();
    return t;
}
} // namespace

// --- PaintTexture ---

uint32_t newTextureLayerId() { return gTextureLayerId++; }

bool validTextureSize(int size) { return size == 1024 || size == 2048 || size == 4096 || size == 8192 || size == 16384; }

namespace {
std::atomic<int> gGlMaxTexture{0};
constexpr uint64_t kGiB = uint64_t(1) << 30;
std::string gbText(uint64_t bytes) { return std::to_string((bytes + kGiB / 2) / kGiB); }
} // namespace

void setTextureHardware(int glMaxTextureSize) { gGlMaxTexture = glMaxTextureSize; }

uint64_t textureColourBytes(int size, int copies) { return uint64_t(size) * uint64_t(size) * 4 * uint64_t(std::max(copies, 1)); }

std::string textureSizeNote(int size, int layers) {
    if (size < kLargeTextureSize) return {};
    const uint64_t need = textureColourBytes(size, layers > 0 ? layers + 2 : 1) + textureColourBytes(size, 2) + 2 * kGiB;
    return std::to_string(size / 1024) + "K is for detail: small and medium brushes stay smooth, big brushes slow down (needs about " +
           gbText(need) + " GB of free memory and 6 GB of video memory).";
}

std::string textureSlowHint() {
    return "Painting zoomed out at 16K is slow: zoom in, use a smaller brush, or start a new texture at 8K.";
}

std::string textureSizeProblem(int size, int layers) {
    if (size < kLargeTextureSize) return {};
    const int glMax = gGlMaxTexture;
    if (glMax > 0 && glMax < size)
        return std::to_string(size / 1024) + "K textures need a graphics card that allows " + std::to_string(size) +
               " texels a side (this one allows " + std::to_string(glMax) + ")";
    // The video memory budget of the profile in effect (overrides and the simulated floor tier included): the texture with
    // its mipmaps (and one more copy while it goes up), with room for the scene. Unknown without a window.
    const uint64_t vramMB = glMax > 0 ? currentPerformanceSettings().vramBudgetMB : 0;
    constexpr uint64_t kNeedVramMB = 6 * 1024;
    if (vramMB > 0 && vramMB < kNeedVramMB) {
        char have[32];
        std::snprintf(have, sizeof have, "%.1f", double(vramMB) / 1024.0);
        return std::to_string(size / 1024) + "K textures need about " + gbText(kNeedVramMB << 20) +
               " GB of video memory (this computer's budget is " + have + " GB); 8K is the largest that fits";
    }
    // System memory: Base + the composite + each layer, one more copy while an edit keeps the undo copy, and room.
    const uint64_t colour = textureColourBytes(size, layers > 0 ? layers + 2 : 1);
    const uint64_t need = colour + textureColourBytes(size, 2) + 2 * kGiB;
    const uint64_t freeBytes = availableMemoryBytes();
    if (freeBytes > 0 && freeBytes < need)
        return std::to_string(size / 1024) + "K textures with " + std::to_string(std::max(layers, 0)) + " layers need about " +
               gbText(need) + " GB of free memory (" + gbText(freeBytes) + " GB free now)";
    return {};
}

void PaintTexture::markDirty(int x0, int y0, int x1, int y1) {
    x0 = std::max(x0, 0), y0 = std::max(y0, 0), x1 = std::min(x1, width), y1 = std::min(y1, height);
    if (x0 >= x1 || y0 >= y1) return;
    const int tilesX = tileCount(width);
    dirtyTiles.resize(size_t(tilesX) * size_t(tileCount(height)), 0);
    for (int ty = y0 / kTextureTile; ty <= (y1 - 1) / kTextureTile; ++ty)
        std::memset(&dirtyTiles[size_t(ty) * size_t(tilesX) + size_t(x0 / kTextureTile)], 1,
                    size_t((x1 - 1) / kTextureTile - x0 / kTextureTile + 1));
    if (dirtyMin.x >= dirtyMax.x) {
        dirtyMin = {x0, y0};
        dirtyMax = {x1, y1};
    } else {
        dirtyMin = glm::min(dirtyMin, glm::ivec2(x0, y0));
        dirtyMax = glm::max(dirtyMax, glm::ivec2(x1, y1));
    }
    ++revision;
}

void PaintTexture::markAllDirty() {
    ++revision;
    dirtyFrom = revision; // older uploads are stale: views re-upload everything
    dirtyMin = {0, 0};
    dirtyMax = {width, height};
    dirtyTiles.assign(size_t(tileCount(width)) * size_t(tileCount(height)), 1);
}

bool PaintTexture::tileDirty(int tx, int ty) const {
    const size_t i = size_t(ty) * size_t(tileCount(width)) + size_t(tx);
    return i < dirtyTiles.size() && dirtyTiles[i];
}

void PaintTexture::clearDirty() {
    dirtyFrom = revision;
    dirtyMin = dirtyMax = glm::ivec2(0);
    std::fill(dirtyTiles.begin(), dirtyTiles.end(), uint8_t(0));
}

size_t textureUploadTexels(const PaintTexture& t) {
    size_t n = 0;
    for (int ty = 0; ty < tileCount(t.height); ++ty)
        for (int tx = 0; tx < tileCount(t.width); ++tx)
            if (t.tileDirty(tx, ty))
                n += size_t(std::min(kTextureTile, t.width - tx * kTextureTile)) *
                     size_t(std::min(kTextureTile, t.height - ty * kTextureTile));
    return n;
}

std::vector<uint8_t> blankFillMask(size_t texels) {
    std::vector<uint8_t> m(texels * 4, 0);
    for (size_t k = 0; k < m.size(); k += 4) m[k] = m[k + 1] = m[k + 2] = 255;
    return m;
}

std::vector<uint8_t>& PaintTexture::target(int layer) {
    if (layers.empty()) return pixels;
    if (layer < 0 || layer >= int(layers.size())) return base;
    TextureLayer& l = layers[size_t(layer)];
    if (l.fill) {
        if (l.mask.size() != texelCount() * 4) l.mask = blankFillMask(texelCount()); // (not painted until now)
        return l.mask;
    }
    return l.rgba;
}

size_t PaintTexture::colourBytes() const {
    size_t n = pixels.size() + base.size() + coverage.size() + sizeof(PaintTexture);
    for (const auto& l : layers) n += l.rgba.size() + sizeof(TextureLayer);
    return n;
}

size_t PaintTexture::bytes() const { return colourBytes() + channelBytes(*this); }

std::shared_ptr<PaintTexture> makeTexture(int width, int height) {
    auto t = std::make_shared<PaintTexture>();
    t->width = std::max(width, 1);
    t->height = std::max(height, 1);
    t->serial = gTextureSerial++;
    t->pixels.assign(t->texelCount() * 4, 255);
    t->markAllDirty();
    return t;
}

std::shared_ptr<PaintTexture> cloneTexture(const PaintTexture& tex) {
    auto t = std::make_shared<PaintTexture>(tex);
    t->serial = gTextureSerial++;
    t->markAllDirty();
    return t;
}

bool hasTexture(const Mesh& m) {
    return m.texture && m.texture->width > 0 && m.hasUvs() && m.uvs.size() == m.triangleCount() * 3 &&
           m.texture->pixels.size() == m.texture->texelCount() * 4;
}

bool paintsTexture(const Mesh& m) { return m.paintToTexture && hasTexture(m); }

PaintTexture& mutableTexture(Mesh& m) {
    if (m.texture.use_count() > 1) m.texture = cloneTexture(*m.texture);
    return *m.texture;
}

// The coverage of a dense mesh's UVs from the texture-painting cache (defined with the tile dabs below); null if it
// can't be made that way.
std::shared_ptr<const std::vector<uint8_t>> cachedCoverage(const Mesh& m, int w, int h);

void ensureCoverage(const Mesh& m, PaintTexture& tex, bool force) {
    const uint64_t fp = uvFingerprint(m);
    if (!force && tex.coverageUvs == fp && tex.coverage.size() == (tex.texelCount() + 7) / 8) return;
    // Dense meshes: from the shared texture-painting cache, built tile by tile in parallel.
    if (!force && m.triangleCount() >= 200000 && m.uvs.size() == m.triangleCount() * 3)
        if (std::shared_ptr<const std::vector<uint8_t>> c = cachedCoverage(m, tex.width, tex.height);
            c && c->size() == (tex.texelCount() + 7) / 8) {
            tex.coverage = *c;
            tex.coverageUvs = fp;
            return;
        }
    tex.coverage.assign((tex.texelCount() + 7) / 8, 0);
    tex.coverageUvs = fp;
    if (m.uvs.size() != m.triangleCount() * 3) return;
    const int w = tex.width, h = tex.height;
    for (size_t t = 0; t < m.triangleCount(); ++t) {
        const TriSetup s(m.uvs[t * 3], m.uvs[t * 3 + 1], m.uvs[t * 3 + 2], w, h);
        visitTriangle(s, w, h, 0, nullptr, 0, 0, w - 1, h - 1, [&](int x, int y, const glm::vec3&, bool) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            tex.coverage[i >> 3] |= uint8_t(1u << (i & 7));
        });
    }
}

void rasterizeUvTriangle(const glm::vec2& uv0, const glm::vec2& uv1, const glm::vec2& uv2, int width, int height,
                         const TexelFn& fn) {
    if (width <= 0 || height <= 0) return;
    const TriSetup s(uv0, uv1, uv2, width, height);
    visitTriangle(s, width, height, 0, nullptr, 0, 0, width - 1, height - 1,
                  [&](int x, int y, const glm::vec3& b, bool) { fn(x, y, b.x, b.y, b.z); });
}

// --- Compositing and sampling ---

void compositeTexture(PaintTexture& t, int x0, int y0, int x1, int y1) {
    x0 = std::max(x0, 0), y0 = std::max(y0, 0), x1 = std::min(x1, t.width), y1 = std::min(y1, t.height);
    if (x0 >= x1 || y0 >= y1) return;
    if (!t.layers.empty() && t.base.size() == t.pixels.size()) {
        parallelRows(y1 - y0, size_t(x1 - x0) * size_t(y1 - y0) * (t.layers.size() + 1), [&](int b, int e) {
            for (int y = y0 + b; y < y0 + e; ++y)
                for (int x = x0; x < x1; ++x) {
                    const size_t i = size_t(y) * size_t(t.width) + size_t(x);
                    compositeTexel(t, i, &t.pixels[i * 4]);
                }
        });
        compositeChannels(t, x0, y0, x1, y1);
    }
    t.markDirty(x0, y0, x1, y1);
}

void compositeTextureAll(PaintTexture& t) {
    compositeTexture(t, 0, 0, t.width, t.height);
    t.markAllDirty();
}

glm::vec3 sampleTexture(const PaintTexture& t, const glm::vec2& uv) {
    if (t.width <= 0 || t.pixels.size() != t.texelCount() * 4) return glm::vec3(1.0f);
    const float fx = std::clamp(uv.x, 0.0f, 1.0f) * float(t.width) - 0.5f;
    const float fy = std::clamp(uv.y, 0.0f, 1.0f) * float(t.height) - 0.5f;
    const int x0 = std::clamp(int(std::floor(fx)), 0, t.width - 1), y0 = std::clamp(int(std::floor(fy)), 0, t.height - 1);
    const int x1 = std::min(x0 + 1, t.width - 1), y1 = std::min(y0 + 1, t.height - 1);
    const float ax = std::clamp(fx - float(x0), 0.0f, 1.0f), ay = std::clamp(fy - float(y0), 0.0f, 1.0f);
    auto at = [&](int x, int y) { return linearRgb(&t.pixels[(size_t(y) * size_t(t.width) + size_t(x)) * 4]); };
    return glm::mix(glm::mix(at(x0, y0), at(x1, y0), ax), glm::mix(at(x0, y1), at(x1, y1), ax), ay);
}

glm::vec3 sampleTextureAt(const Mesh& m, uint32_t tri, const glm::vec3& point) {
    if (!hasTexture(m) || tri >= m.triangleCount()) return glm::vec3(1.0f);
    const glm::uvec3& t = m.triangles[tri];
    const glm::vec3 a = m.positions[t.x], b = m.positions[t.y], c = m.positions[t.z];
    const glm::vec3 v0 = b - a, v1 = c - a, v2 = point - a;
    const float d00 = glm::dot(v0, v0), d01 = glm::dot(v0, v1), d11 = glm::dot(v1, v1);
    const float d20 = glm::dot(v2, v0), d21 = glm::dot(v2, v1);
    const float den = d00 * d11 - d01 * d01;
    float v = 0.0f, w = 0.0f;
    if (std::abs(den) > 1e-20f) {
        v = (d11 * d20 - d01 * d21) / den;
        w = (d00 * d21 - d01 * d20) / den;
    }
    const glm::vec2 uv = m.uvs[size_t(tri) * 3] * (1.0f - v - w) + m.uvs[size_t(tri) * 3 + 1] * v + m.uvs[size_t(tri) * 3 + 2] * w;
    return sampleTexture(*m.texture, uv);
}

// --- Brush ---

bool TexturePainter::begin(Mesh& mesh, uint32_t channels) {
    active_ = false;
    tiles_.clear();
    dab_ = 0;
    smoothRadius_ = 0;
    smoothTopo_.reset();
    if (!paintsTexture(mesh)) return false;
    const PaintTexture& t = *mesh.texture;
    layer_ = t.layers.empty() ? -1 : std::clamp(t.activeLayer, -1, int(t.layers.size()) - 1);
    if (!textureLayerEditable(t, layer_)) return false;
    channels_ = channels & enabledChannelMask(t);
    // Painting a Fill layer paints its mask: coverage only, whatever the brush's material.
    if (layer_ >= 0 && t.layers[size_t(layer_)].fill) channels_ = 1u;
    if (!channels_) return false;
    PaintTexture& tex = mutableTexture(mesh);
    syncLayerChannels(tex); // every layer has an image for every enabled channel
    if (!useTilePath(mesh, tex)) ensureCoverage(mesh, tex); // (the per-triangle dab pads islands with it)
    tilesX_ = (tex.width + kTextureTile - 1) / kTextureTile;
    tilesY_ = (tex.height + kTextureTile - 1) / kTextureTile;
    tiles_.resize(size_t(tilesX_) * size_t(tilesY_));
    tilePtr_ = std::make_unique<std::atomic<Tile*>[]>(tiles_.size());
    for (size_t i = 0; i < tiles_.size(); ++i) tilePtr_[i].store(nullptr, std::memory_order_relaxed);
    active_ = true;
    return true;
}

TileImage* TexturePainter::channelTarget(PaintTexture& tex, int c) const {
    if (c <= 0 || c >= kChannelCount || !(channels_ & (1u << c)) || !channelEnabled(tex, Channel(c))) return nullptr;
    if (layer_ >= 0) {
        if (layer_ >= int(tex.layers.size())) return nullptr;
        TileImage& img = tex.layers[size_t(layer_)].channels[size_t(c)].image;
        return img.valid() && img.width() == tex.width && img.height() == tex.height ? &img : nullptr;
    }
    return &tex.channels[size_t(c)].base;
}

TexturePainter::Tile& TexturePainter::tile(uint32_t index, const std::vector<uint8_t>& target, int width, int height,
                                           PaintTexture& tex) {
    if (Tile* made = tilePtr_[index].load(std::memory_order_acquire)) return *made;
    std::lock_guard<std::mutex> lock(tileMutex_);
    std::unique_ptr<Tile>& slot = tiles_[index];
    if (slot) return *slot;
    slot = std::make_unique<Tile>();
    Tile& t = *slot;
    constexpr size_t n = size_t(kTextureTile) * kTextureTile;
    t.original.assign(n * 4, 0);
    t.coverage.assign(n, 0.0f);
    t.stamp.assign(n, 0);
    const int tx = int(index % uint32_t(tilesX_)) * kTextureTile, ty = int(index / uint32_t(tilesX_)) * kTextureTile;
    const int cw = std::min(kTextureTile, width - tx), ch = std::min(kTextureTile, height - ty);
    for (int y = 0; y < ch; ++y)
        std::memcpy(&t.original[size_t(y) * kTextureTile * 4], &target[(size_t(ty + y) * size_t(width) + size_t(tx)) * 4],
                    size_t(cw) * 4);
    // The material channels: keep the old tile for undo and make the image's tile writable.
    for (int c = 1; c < kChannelCount; ++c) {
        TileImage* img = channelTarget(tex, c);
        if (!img) continue;
        ChannelTile& ct = t.channels[size_t(c)];
        ct.original = img->tilePtr(index);
        if (ct.original && !ct.original->uniform) {
            ct.origTexels = ct.original->data.data();
            ct.origStride = img->texelBytes();
        } else {
            img->texel(tx, ty, ct.origValue); // the uniform value or the fill, as one raw texel
            ct.origTexels = ct.origValue;
            ct.origStride = 0;
        }
        ct.texels = img->writableTile(index);
    }
    tilePtr_[index].store(&t, std::memory_order_release);
    return t;
}

// --- Texel-tile dabs for dense meshes ---

namespace {

struct DabMirror {
    glm::vec3 center, viewDir, aUp, aRight;
    uint32_t stamp;
};

std::atomic<int> gDabPath{0}; // TexturePainter::Path

constexpr uint32_t kNoTri = UINT32_MAX;
constexpr size_t kTexelMapBudget = 4096; // cached texel tiles (32 KB each): 128 MB at most

uint64_t mixKey(uint64_t h, uint64_t v) { return (h ^ (v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2))) * 1099511628211ull; }

} // namespace

// The UV triangles binned per kTextureTile tile: each triangle in every tile its UV box (grown by the gutter)
// touches, in triangle order.
struct UvTileIndex {
    uint64_t key = 0;
    int tilesX = 0, tilesY = 0;
    std::vector<uint8_t> triTiles;  // 4 per triangle: tile x0, y0, x1, y1 (x0 > x1: none); tiles per side <= 256
    std::vector<uint32_t> binStart; // tilesX * tilesY + 1
    std::vector<uint32_t> bins;
    size_t bytes = 0; // set once built (texturePaintCacheBytes)
};

// One tile's texels: the triangle and barycentrics (b1, b2 as 16 bits) of each, kNoTri where no island reaches.
struct TexelMapTile {
    std::vector<uint32_t> tri;
    std::vector<uint16_t> bary;
    // Texels more than one island triangle covers (overlapping UVs, e.g. mirrored halves), in texel order: the
    // other triangles, painted after the first as the per-triangle dab would.
    struct Extra {
        uint16_t li;
        uint16_t b1, b2;
        uint32_t tri;
    };
    std::vector<Extra> extras;
    uint64_t used = 0;
};
struct TexelMapCache {
    uint64_t key = 0;
    std::vector<std::unique_ptr<TexelMapTile>> tiles;
    size_t live = 0;
    uint64_t clock = 0;
    // Bytes of the tiles' maps, kept as they are built and dropped, so memory readouts never walk `tiles`.
    std::atomic<size_t> bytes{0};
};

static size_t texelMapBytes(const TexelMapTile& t) {
    return sizeof(TexelMapTile) + t.tri.size() * sizeof(uint32_t) + t.bary.size() * sizeof(uint16_t) +
           t.extras.size() * sizeof(TexelMapTile::Extra);
}

namespace {

uint64_t paintKey(const Mesh& m, int w, int h) {
    return mixKey(mixKey(uvFingerprint(m), m.triangleCount()), uint64_t(uint32_t(w)) << 32 | uint64_t(uint32_t(h)));
}
uint64_t texelMapKey(const Mesh& m, const PaintTexture& t) { return paintKey(m, t.width, t.height); }

std::shared_ptr<const UvTileIndex> buildUvIndex(const Mesh& m, int width, int height, uint64_t key) {
    auto idx = std::make_shared<UvTileIndex>();
    idx->key = key;
    idx->tilesX = tileCount(width);
    idx->tilesY = tileCount(height);
    const size_t nt = m.triangleCount();
    idx->triTiles.resize(nt * 4);
    const float w = float(width), h = float(height), pad = float(kTextureGutter + 1);
    const int tx1max = idx->tilesX - 1, ty1max = idx->tilesY - 1;
    poolFor(nt, [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            uint8_t* o = &idx->triTiles[i * 4];
            const glm::vec2 a = m.uvs[i * 3], c = m.uvs[i * 3 + 1], d = m.uvs[i * 3 + 2];
            const float minX = std::min({a.x, c.x, d.x}) * w - 0.5f - pad, maxX = std::max({a.x, c.x, d.x}) * w - 0.5f + pad;
            const float minY = std::min({a.y, c.y, d.y}) * h - 0.5f - pad, maxY = std::max({a.y, c.y, d.y}) * h - 0.5f + pad;
            if (!(minX <= maxX && minY <= maxY) || maxX < 0.0f || maxY < 0.0f || minX >= w || minY >= h) {
                o[0] = 1, o[1] = 0, o[2] = 0, o[3] = 0;
                continue;
            }
            o[0] = uint8_t(std::clamp(int(std::floor(minX)) / kTextureTile, 0, tx1max));
            o[1] = uint8_t(std::clamp(int(std::floor(minY)) / kTextureTile, 0, ty1max));
            o[2] = uint8_t(std::clamp(int(std::ceil(maxX)) / kTextureTile, 0, tx1max));
            o[3] = uint8_t(std::clamp(int(std::ceil(maxY)) / kTextureTile, 0, ty1max));
        }
    }, 65536);
    // Bins in triangle order, on every core: each block of triangles counts its tiles, a prefix over (tile,
    // block) gives every block its place in each bin, then the blocks fill in parallel.
    const size_t tiles = size_t(idx->tilesX) * size_t(idx->tilesY);
    const size_t blocks = std::clamp<size_t>(nt / 65536, 1, 32), per = (nt + blocks - 1) / blocks;
    std::vector<uint32_t> counts(blocks * tiles, 0);
    auto forTiles = [&](size_t i, auto&& fn) {
        const uint8_t* o = &idx->triTiles[i * 4];
        if (o[0] > o[2]) return;
        for (int ty = o[1]; ty <= o[3]; ++ty)
            for (int tx = o[0]; tx <= o[2]; ++tx) fn(size_t(ty) * size_t(idx->tilesX) + size_t(tx));
    };
    ThreadPool::shared().run(blocks, [&](size_t b) {
        uint32_t* c = &counts[b * tiles];
        for (size_t i = b * per; i < std::min(nt, (b + 1) * per); ++i) forTiles(i, [&](size_t k) { ++c[k]; });
    });
    idx->binStart.assign(tiles + 1, 0);
    uint32_t running = 0;
    for (size_t k = 0; k < tiles; ++k) {
        idx->binStart[k] = running;
        for (size_t b = 0; b < blocks; ++b) { // (per tile, the blocks in order)
            const uint32_t n = counts[b * tiles + k];
            counts[b * tiles + k] = running; // now: where block b writes into bin k
            running += n;
        }
    }
    idx->binStart[tiles] = running;
    idx->bins.resize(running);
    ThreadPool::shared().run(blocks, [&](size_t b) {
        uint32_t* at = &counts[b * tiles];
        for (size_t i = b * per; i < std::min(nt, (b + 1) * per); ++i) forTiles(i, [&](size_t k) { idx->bins[at[k]++] = uint32_t(i); });
    });
    idx->bytes = sizeof(UvTileIndex) + idx->triTiles.size() + (idx->binStart.size() + idx->bins.size()) * sizeof(uint32_t);
    return idx;
}

// The coverage bitmap (PaintTexture::coverage) from the bins, tiles in parallel: a tile's texels are whole bytes
// of the bitmap (64 texels per row), so tiles never share a byte. Needs widths that are multiples of 64.
std::vector<uint8_t> coverageFromIndex(const Mesh& m, int w, int h, const UvTileIndex& idx) {
    std::vector<uint8_t> cov((size_t(w) * size_t(h) + 7) / 8, 0);
    poolFor(size_t(idx.tilesX) * size_t(idx.tilesY), [&](size_t b, size_t e) {
        for (size_t ti = b; ti < e; ++ti) {
            const int x0 = int(ti % size_t(idx.tilesX)) * kTextureTile, y0 = int(ti / size_t(idx.tilesX)) * kTextureTile;
            const int x1 = std::min(x0 + kTextureTile, w) - 1, y1 = std::min(y0 + kTextureTile, h) - 1;
            for (uint32_t k = idx.binStart[ti]; k < idx.binStart[ti + 1]; ++k) {
                const uint32_t tri = idx.bins[k];
                const TriSetup s(m.uvs[size_t(tri) * 3], m.uvs[size_t(tri) * 3 + 1], m.uvs[size_t(tri) * 3 + 2], w, h);
                visitTriangle(s, w, h, 0, nullptr, x0, y0, x1, y1, [&](int x, int y, const glm::vec3&, bool) {
                    const size_t i = size_t(y) * size_t(w) + size_t(x);
                    cov[i >> 3] |= uint8_t(1u << (i & 7));
                });
            }
        }
    }, 1);
    return cov;
}

// What smoothDab needs of the mesh's connectivity: each triangle's UV island (triangles that share a vertex at the same UV
// are one island, 1-based) and the triangles around each vertex (to find the triangle across an island's border).
} // namespace

struct SmoothWindow;

struct SmoothTopo {
    std::vector<uint32_t> island;
    std::vector<uint32_t> vtStart; // vertexCount + 1
    std::vector<uint32_t> vt;      // 3 per triangle
    std::vector<uint32_t> partner; // per triangle edge (corner c to c + 1): the triangle across it when the island ends there, else UINT32_MAX
    // The tile windows smoothDab built (geometry only: they hold no colour), kept with the layout so every stroke after the
    // first on a layout reuses them. Valid for one set of radii (windowsKey); at most kMaxWindows are kept.
    mutable std::vector<std::shared_ptr<SmoothWindow>> windows;
    mutable uint64_t windowsKey = 0;
    mutable std::atomic<int> windowCount{0};
};

static std::shared_ptr<const SmoothTopo> buildSmoothTopo(const Mesh& m) {
    auto topo = std::make_shared<SmoothTopo>();
    const size_t nv = m.vertexCount(), nt = m.triangleCount();
    std::vector<uint32_t> parent, first(nv, UINT32_MAX);
    std::vector<glm::vec2> firstUv(nv);
    std::unordered_multimap<uint32_t, std::pair<glm::vec2, uint32_t>> more; // the vertices with several UVs (seams)
    auto find = [&](uint32_t a) {
        while (parent[a] != a) a = parent[a] = parent[parent[a]];
        return a;
    };
    auto node = [&](uint32_t v, const glm::vec2& uv) {
        if (first[v] == UINT32_MAX) {
            first[v] = uint32_t(parent.size());
            firstUv[v] = uv;
            parent.push_back(first[v]);
            return first[v];
        }
        if (firstUv[v] == uv) return first[v];
        const auto range = more.equal_range(v);
        for (auto it = range.first; it != range.second; ++it)
            if (it->second.first == uv) return it->second.second;
        const uint32_t id = uint32_t(parent.size());
        parent.push_back(id);
        more.emplace(v, std::make_pair(uv, id));
        return id;
    };
    std::vector<uint32_t> corner(nt);
    topo->vtStart.assign(nv + 1, 0);
    for (size_t t = 0; t < nt; ++t) {
        uint32_t n[3];
        for (int c = 0; c < 3; ++c) {
            n[c] = node(m.triangles[t][c], m.uvs[t * 3 + size_t(c)]);
            ++topo->vtStart[m.triangles[t][c] + 1];
        }
        for (int c = 1; c < 3; ++c) parent[find(n[c])] = find(n[0]);
        corner[t] = n[0];
    }
    topo->island.resize(nt);
    for (size_t t = 0; t < nt; ++t) topo->island[t] = find(corner[t]) + 1;
    for (size_t v = 0; v < nv; ++v) topo->vtStart[v + 1] += topo->vtStart[v];
    topo->vt.resize(nt * 3);
    std::vector<uint32_t> fill(topo->vtStart.begin(), topo->vtStart.end() - 1);
    for (size_t t = 0; t < nt; ++t)
        for (int c = 0; c < 3; ++c) topo->vt[fill[m.triangles[t][c]]++] = uint32_t(t);
    topo->partner.assign(nt * 3, UINT32_MAX);
    poolFor(nt, [&](size_t b, size_t e) {
        for (size_t t = b; t < e; ++t) {
            const glm::uvec3 tv = m.triangles[t];
            for (int c = 0; c < 3; ++c) {
                const uint32_t va = tv[c], vb = tv[(c + 1) % 3];
                for (uint32_t k = topo->vtStart[va]; k < topo->vtStart[va + 1]; ++k) {
                    const uint32_t t2 = topo->vt[k];
                    if (t2 == t) continue;
                    const glm::uvec3 ov = m.triangles[t2];
                    int ia = -1, ib = -1;
                    for (int c2 = 0; c2 < 3; ++c2) {
                        if (ov[c2] == va) ia = c2;
                        if (ov[c2] == vb) ib = c2;
                    }
                    if (ia < 0 || ib < 0) continue;
                    const glm::vec2 ua = m.uvs[t * 3 + size_t(c)], ub = m.uvs[t * 3 + size_t((c + 1) % 3)];
                    const glm::vec2 pa = m.uvs[size_t(t2) * 3 + size_t(ia)], pb = m.uvs[size_t(t2) * 3 + size_t(ib)];
                    // (the same two UVs: the edge is inside the island; the UVs are texels / size, so compare as stored)
                    if (!(ua == pa && ub == pb)) topo->partner[t * 3 + size_t(c)] = t2;
                    break;
                }
            }
        }
    }, 4096);
    return topo;
}

namespace {

// Texture-painting caches by UV layout and texture size (not by texture: copies, undo steps and new textures on
// the same UVs share them): the UV bins, the texel maps and the coverage. The two most recent layouts are kept.
struct PaintCacheEntry {
    uint64_t key = 0;
    std::shared_ptr<const UvTileIndex> index;
    std::shared_ptr<TexelMapCache> maps;
    std::shared_ptr<const std::vector<uint8_t>> coverage;
    std::shared_ptr<const SmoothTopo> smooth;
};
std::mutex gPaintCacheMutex;
std::vector<PaintCacheEntry> gPaintCache; // most recent first

PaintCacheEntry paintCache(const Mesh& m, int w, int h, uint64_t key) {
    std::lock_guard lock(gPaintCacheMutex);
    for (size_t i = 0; i < gPaintCache.size(); ++i)
        if (gPaintCache[i].key == key) {
            std::rotate(gPaintCache.begin(), gPaintCache.begin() + std::ptrdiff_t(i), gPaintCache.begin() + std::ptrdiff_t(i) + 1);
            return gPaintCache[0];
        }
    PaintCacheEntry e;
    e.key = key;
    e.index = buildUvIndex(m, w, h, key);
    auto maps = std::make_shared<TexelMapCache>();
    maps->key = key;
    maps->tiles.resize(size_t(e.index->tilesX) * size_t(e.index->tilesY));
    e.maps = std::move(maps);
    gPaintCache.insert(gPaintCache.begin(), e);
    if (gPaintCache.size() > 2) gPaintCache.resize(2);
    return e;
}

// The texel map of tile `ti`: every island texel's triangle (exact top-left rule, as rasterizeUvTriangle), and
// every gutter texel's nearest island point within kTextureGutter texels.
std::unique_ptr<TexelMapTile> buildTexelMap(const Mesh& m, const PaintTexture& t, const UvTileIndex& idx, size_t ti) {
    auto map = std::make_unique<TexelMapTile>();
    constexpr size_t n = size_t(kTextureTile) * kTextureTile;
    map->tri.assign(n, kNoTri);
    map->bary.assign(n * 2, 0);
    std::vector<float> dist(n, std::numeric_limits<float>::max());
    const int x0 = int(ti % size_t(idx.tilesX)) * kTextureTile, y0 = int(ti / size_t(idx.tilesX)) * kTextureTile;
    const int x1 = std::min(x0 + kTextureTile, t.width) - 1, y1 = std::min(y0 + kTextureTile, t.height) - 1;
    auto put = [&](size_t li, uint32_t tri, const glm::vec3& b) {
        map->tri[li] = tri;
        map->bary[li * 2] = uint16_t(std::lround(std::clamp(b.y, 0.0f, 1.0f) * 65535.0f));
        map->bary[li * 2 + 1] = uint16_t(std::lround(std::clamp(b.z, 0.0f, 1.0f) * 65535.0f));
    };
    // Pass 1, island texels: every bin triangle without the gutter. The bin holds every triangle that reaches the
    // tile, so this is also the tile's coverage (no texture-wide coverage needed).
    for (uint32_t k = idx.binStart[ti]; k < idx.binStart[ti + 1]; ++k) {
        const uint32_t tri = idx.bins[k];
        const TriSetup s(m.uvs[size_t(tri) * 3], m.uvs[size_t(tri) * 3 + 1], m.uvs[size_t(tri) * 3 + 2], t.width, t.height);
        visitTriangle(s, t.width, t.height, 0, nullptr, x0, y0, x1, y1, [&](int x, int y, const glm::vec3& b, bool) {
            const size_t li = size_t(y - y0) * kTextureTile + size_t(x - x0);
            if (dist[li] < 0.0f) { // overlapping UVs: the texel's other triangles
                map->extras.push_back({uint16_t(li), uint16_t(std::lround(std::clamp(b.y, 0.0f, 1.0f) * 65535.0f)),
                                       uint16_t(std::lround(std::clamp(b.z, 0.0f, 1.0f) * 65535.0f)), tri});
                return;
            }
            dist[li] = -1.0f;
            put(li, tri, b);
        });
    }
    // Uncovered texels of the tile as a summed-area table: a triangle needs the gutter pass only when its grown
    // box holds one (most triangles of a dense mesh lie inside an island and cost nothing more).
    constexpr int S = kTextureTile + 1;
    std::array<uint16_t, size_t(S) * S> sat{};
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            const int ly = y - y0 + 1, lx = x - x0 + 1;
            const bool cov = dist[size_t(y - y0) * kTextureTile + size_t(x - x0)] < 0.0f;
            sat[size_t(ly) * S + size_t(lx)] = uint16_t((cov ? 0 : 1) + sat[size_t(ly - 1) * S + size_t(lx)] +
                                                        sat[size_t(ly) * S + size_t(lx - 1)] - sat[size_t(ly - 1) * S + size_t(lx - 1)]);
        }
    auto uncovered = [&](int bx0, int by0, int bx1, int by1) { // texel box (inclusive), clipped to the tile
        bx0 = std::max(bx0, x0) - x0, by0 = std::max(by0, y0) - y0, bx1 = std::min(bx1, x1) - x0, by1 = std::min(by1, y1) - y0;
        if (bx0 > bx1 || by0 > by1) return false;
        return sat[size_t(by1 + 1) * S + size_t(bx1 + 1)] - sat[size_t(by0) * S + size_t(bx1 + 1)] -
                   sat[size_t(by1 + 1) * S + size_t(bx0)] + sat[size_t(by0) * S + size_t(bx0)] > 0;
    };
    // Pass 2, gutter texels: the nearest island point of the triangles near uncovered texels.
    for (uint32_t k = idx.binStart[ti]; k < idx.binStart[ti + 1]; ++k) {
        const uint32_t tri = idx.bins[k];
        // The texel box (as TriSetup::bounds) from the UVs alone: most triangles are skipped without a setup.
        const glm::vec2 a = m.uvs[size_t(tri) * 3], bb = m.uvs[size_t(tri) * 3 + 1], cc = m.uvs[size_t(tri) * 3 + 2];
        const float fw = float(t.width), fh = float(t.height);
        const int bx0 = int(std::floor(std::min({a.x, bb.x, cc.x}) * fw - 0.5f)) - kTextureGutter;
        const int by0 = int(std::floor(std::min({a.y, bb.y, cc.y}) * fh - 0.5f)) - kTextureGutter;
        const int bx1 = int(std::ceil(std::max({a.x, bb.x, cc.x}) * fw - 0.5f)) + kTextureGutter;
        const int by1 = int(std::ceil(std::max({a.y, bb.y, cc.y}) * fh - 0.5f)) + kTextureGutter;
        if (!uncovered(bx0, by0, bx1, by1)) continue;
        const TriSetup s(a, bb, cc, t.width, t.height);
        if (!s.valid) continue;
        visitTriangle(s, t.width, t.height, kTextureGutter, nullptr, x0, y0, x1, y1, [&](int x, int y, const glm::vec3& b, bool inside) {
            const size_t li = size_t(y - y0) * kTextureTile + size_t(x - x0);
            if (inside || dist[li] < 0.0f) return; // island texels came from pass 1
            const glm::vec2 q = s.t[0] * b.x + s.t[1] * b.y + s.t[2] * b.z, c(float(x) + 0.5f, float(y) + 0.5f);
            const float d2 = glm::dot(q - c, q - c);
            if (d2 < dist[li]) {
                dist[li] = d2;
                put(li, tri, b);
            }
        });
    }
    std::stable_sort(map->extras.begin(), map->extras.end(),
                     [](const TexelMapTile::Extra& a, const TexelMapTile::Extra& b) { return a.li < b.li; });
    return map;
}

// The tiles a triangle spanning several tiles can paint under the brush sphere: the affine texel -> 3D map turns
// the sphere into an ellipse in texel space (as the per-triangle dab clips), grown by the gutter. False if none.
bool sphereTiles(const Mesh& m, uint32_t tri, int w, int h, const glm::vec3& center, float r2, int& tx0, int& ty0, int& tx1, int& ty1) {
    const TriSetup su(m.uvs[size_t(tri) * 3], m.uvs[size_t(tri) * 3 + 1], m.uvs[size_t(tri) * 3 + 2], w, h);
    if (!su.valid) return false;
    const glm::uvec3& tv = m.triangles[tri];
    const glm::vec3 P0 = m.positions[tv.x], P1 = m.positions[tv.y], P2 = m.positions[tv.z];
    const glm::vec2 e1 = su.t[1] - su.t[0], e2 = su.t[2] - su.t[0];
    const float det = e1.x * e2.y - e1.y * e2.x;
    if (std::abs(det) < 1e-12f) return false;
    const glm::vec3 q1 = P1 - P0, q2 = P2 - P0;
    const glm::vec3 Ax = (q1 * e2.y - q2 * e1.y) / det, Ay = (q2 * e1.x - q1 * e2.x) / det;
    const float mxx = glm::dot(Ax, Ax), mxy = glm::dot(Ax, Ay), myy = glm::dot(Ay, Ay);
    const float mdet = mxx * myy - mxy * mxy;
    int x0 = 0, y0 = 0, x1 = w - 1, y1 = h - 1;
    if (mdet > 1e-30f) {
        const glm::vec3 rel = center - P0;
        const float bx = glm::dot(Ax, rel), by = glm::dot(Ay, rel);
        const float dx = (myy * bx - mxy * by) / mdet, dy = (mxx * by - mxy * bx) / mdet;
        const glm::vec3 closest = P0 + Ax * dx + Ay * dy;
        const float k = r2 - glm::dot(closest - center, closest - center);
        if (k < 0.0f) return false;
        const float hx = std::sqrt(k * myy / mdet), hy = std::sqrt(k * mxx / mdet);
        const glm::vec2 c = su.t[0] + glm::vec2(dx, dy);
        x0 = int(std::floor(c.x - hx)) - kTextureGutter - 1, x1 = int(std::ceil(c.x + hx)) + kTextureGutter + 1;
        y0 = int(std::floor(c.y - hy)) - kTextureGutter - 1, y1 = int(std::ceil(c.y + hy)) + kTextureGutter + 1;
    }
    int bx0, by0, bx1, by1;
    su.bounds(w, h, kTextureGutter, bx0, by0, bx1, by1);
    x0 = std::max(x0, bx0), y0 = std::max(y0, by0), x1 = std::min(x1, bx1), y1 = std::min(y1, by1);
    if (x0 > x1 || y0 > y1) return false;
    tx0 = x0 / kTextureTile, ty0 = y0 / kTextureTile, tx1 = x1 / kTextureTile, ty1 = y1 / kTextureTile;
    return true;
}

} // namespace

struct TexturePainter::DabContext {
    Mesh& mesh;
    const BVH& bvh;
    const DabParams& p;
    PaintTexture& tex;
    std::vector<uint8_t>& target;
    float s;
    bool useAlpha, masked, normals;
    float r, r2;
    const std::vector<DabMirror>& mirrors;
};

void TexturePainter::setPath(Path path) { gDabPath = int(path); }

void TexturePainter::prewarm(Mesh& mesh, const BVH* bvh, std::span<const glm::vec3> centers, float radius) {
    if (!paintsTexture(mesh)) return;
    PaintTexture& tex = *mesh.texture; // (only its caches change)
    if (!useTilePath(mesh, tex)) {
        ensureCoverage(mesh, tex);
        return;
    }
    if (!bvh || centers.empty() || radius <= 0.0f) return;
    std::vector<DabMirror> mirrors;
    for (const glm::vec3& c : centers) mirrors.push_back({c, glm::vec3(0, 0, -1), glm::vec3(0, 1, 0), glm::vec3(1, 0, 0), 0});
    DabParams dp;
    dp.center = centers[0];
    dp.radius = radius;
    dp.strength = 0.0f;
    const DabContext ctx{mesh, *bvh, dp, tex, tex.pixels, 0.0f, false, false, false, radius, radius * radius, mirrors};
    std::vector<std::pair<glm::ivec2, glm::ivec2>> rects;
    dabTiles(ctx, [](Tile&, size_t, int, int, float, float) {}, false, rects);
}

void prewarmTexturePainting(Mesh& mesh, const BVH* bvh, std::span<const glm::vec3> centers, float radius) {
    TexturePainter painter;
    painter.prewarm(mesh, bvh, centers, radius);
}

std::shared_ptr<const SmoothTopo> cachedSmoothTopo(const Mesh& m, int w, int h) {
    const uint64_t key = paintKey(m, w, h);
    {
        std::lock_guard lock(gPaintCacheMutex);
        for (const PaintCacheEntry& c : gPaintCache)
            if (c.key == key && c.smooth && c.smooth->vtStart.size() == m.vertexCount() + 1) return c.smooth;
    }
    auto topo = buildSmoothTopo(m);
    std::lock_guard lock(gPaintCacheMutex);
    for (PaintCacheEntry& c : gPaintCache)
        if (c.key == key) c.smooth = topo;
    return topo;
}

std::shared_ptr<const std::vector<uint8_t>> cachedCoverage(const Mesh& m, int w, int h) {
    if (w % kTextureTile != 0 || tileCount(w) > 256 || tileCount(h) > 256) return nullptr;
    const uint64_t key = paintKey(m, w, h);
    const PaintCacheEntry e = paintCache(m, w, h, key);
    if (e.coverage) return e.coverage;
    auto cov = std::make_shared<const std::vector<uint8_t>>(coverageFromIndex(m, w, h, *e.index));
    std::lock_guard lock(gPaintCacheMutex);
    for (PaintCacheEntry& c : gPaintCache)
        if (c.key == key) c.coverage = cov;
    return cov;
}

void clearTexturePaintCaches() {
    std::lock_guard lock(gPaintCacheMutex);
    gPaintCache.clear();
}

size_t texturePaintCacheBytes() {
    std::lock_guard lock(gPaintCacheMutex);
    size_t n = 0;
    for (const PaintCacheEntry& e : gPaintCache) { // (counters only: safe while a dab builds texel maps)
        if (e.index) n += e.index->bytes;
        if (e.coverage) n += e.coverage->size();
        if (e.maps) n += e.maps->bytes.load(std::memory_order_relaxed);
    }
    return n;
}


bool TexturePainter::useTilePath(const Mesh& mesh, PaintTexture& tex, bool force) const {
    const Path path = Path(gDabPath.load());
    if (path == Path::Triangles && !force) return false;
    if (tileCount(tex.width) > 256 || tileCount(tex.height) > 256) return false;
    if (path == Path::Auto && !force && mesh.triangleCount() * 64 < tex.texelCount()) return false;
    const uint64_t key = texelMapKey(mesh, tex);
    if (!tex.uvIndex || tex.uvIndex->key != key || !tex.texelMaps || tex.texelMaps->key != key) {
        const PaintCacheEntry e = paintCache(mesh, tex.width, tex.height, key);
        tex.uvIndex = e.index;
        tex.texelMaps = e.maps;
    }
    return true; // (the tile path needs no texture-wide coverage: each texel map finds its tile's own)
}

template <class Paint>
size_t TexturePainter::dabTiles(const DabContext& c, const Paint& paint, bool composite,
                                std::vector<std::pair<glm::ivec2, glm::ivec2>>& rects,
                                const std::function<void(const std::vector<uint32_t>&)>* prepare) {
    const UvTileIndex& idx = *c.tex.uvIndex;
    TexelMapCache& cache = *c.tex.texelMaps;
    const Mesh& mesh = c.mesh;
    const int w = c.tex.width, h = c.tex.height;
    // 1. The tiles under the brush: every tile a triangle of a BVH leaf touching the sphere can reach.
    const size_t tiles = cache.tiles.size();
    touchedFlag_.assign(tiles, 0);
    touched_.clear();
    struct Leaf {
        std::span<const uint32_t> tris;
        uint32_t mirror;
    };
    std::vector<Leaf> leaves;
    for (uint32_t mi = 0; mi < uint32_t(c.mirrors.size()); ++mi)
        c.bvh.forEachLeafInSphere(c.mirrors[mi].center, c.r, [&](std::span<const uint32_t> tris) { leaves.push_back({tris, mi}); });
    // The leaves' triangles mark their tiles on every core (a flag set from two threads is still just set).
    poolFor(leaves.size(), [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) {
            const glm::vec3& center = c.mirrors[leaves[k].mirror].center;
            for (uint32_t t : leaves[k].tris) {
                const uint8_t* o = &idx.triTiles[size_t(t) * 4];
                if (o[0] > o[2]) continue;
                int tx0 = o[0], ty0 = o[1], tx1 = o[2], ty1 = o[3];
                // A triangle wider than a tile (big triangles, UV seams): only the tiles the sphere can reach.
                if ((tx1 - tx0 > 1 || ty1 - ty0 > 1) && !sphereTiles(mesh, t, w, h, center, c.r2, tx0, ty0, tx1, ty1)) continue;
                for (int ty = ty0; ty <= ty1; ++ty)
                    for (int tx = tx0; tx <= tx1; ++tx) {
                        uint8_t& flag = touchedFlag_[size_t(ty) * size_t(idx.tilesX) + size_t(tx)];
                        AtomicRef<uint8_t> f(flag);
                        if (!f.load(std::memory_order_relaxed)) f.store(1, std::memory_order_relaxed);
                    }
            }
        }
    }, 256);
    for (uint32_t i = 0; i < uint32_t(tiles); ++i)
        if (touchedFlag_[i]) touched_.push_back(i);
    if (touched_.empty()) return 0;
    // 2. Room in the texel map cache: drop the least recently used tiles this dab doesn't need.
    ++cache.clock;
    size_t missing = 0;
    for (uint32_t i : touched_) {
        if (cache.tiles[i]) cache.tiles[i]->used = cache.clock;
        else ++missing;
    }
    if (cache.live + missing > kTexelMapBudget) {
        std::vector<std::pair<uint64_t, uint32_t>> old;
        for (uint32_t i = 0; i < uint32_t(tiles); ++i)
            if (cache.tiles[i] && !touchedFlag_[i]) old.push_back({cache.tiles[i]->used, i});
        std::sort(old.begin(), old.end());
        for (const auto& [used, i] : old) {
            if (cache.live + missing <= kTexelMapBudget) break;
            cache.bytes.fetch_sub(texelMapBytes(*cache.tiles[i]), std::memory_order_relaxed);
            cache.tiles[i].reset();
            --cache.live;
        }
    }
    cache.live += missing;
    if (prepare && c.s > 0.0f) (*prepare)(touched_);
    // 3. Every texel of those tiles, tiles in parallel (each texel in one tile: the same result on any thread count).
    struct Result {
        glm::ivec2 lo{INT32_MAX}, hi{INT32_MIN};
        size_t changed = 0;
    };
    std::vector<Result> results(touched_.size());
    ThreadPool::shared().run(touched_.size(), [&](size_t job) {
        const uint32_t ti = touched_[job];
        std::unique_ptr<TexelMapTile>& slot = cache.tiles[ti];
        if (!slot) {
            slot = buildTexelMap(mesh, c.tex, idx, ti);
            slot->used = cache.clock;
            cache.bytes.fetch_add(texelMapBytes(*slot), std::memory_order_relaxed);
        }
        const TexelMapTile& map = *slot;
        if (c.s <= 0.0f) return; // prewarm: only the texel maps
        Result& res = results[job];
        const int x0 = int(ti % uint32_t(idx.tilesX)) * kTextureTile, y0 = int(ti / uint32_t(idx.tilesX)) * kTextureTile;
        const int x1 = std::min(x0 + kTextureTile, w), y1 = std::min(y0 + kTextureTile, h);
        Tile* rec = nullptr;
        uint32_t last = kNoTri;
        bool lastHidden = false;
        glm::vec3 P0{}, P1{}, P2{}, N0{}, N1{}, N2{}, faceN{};
        float m0 = 0, m1 = 0, m2 = 0;
        size_t extra = 0;
        // One texel from one of its triangles, for every mirror (each mirror writes a texel once).
        auto texel = [&](int x, int y, size_t li, uint32_t tri, uint16_t ub1, uint16_t ub2) {
                if (tri != last) {
                    last = tri;
                    lastHidden = mesh.triangleHidden(tri);
                    const glm::uvec3& tv = mesh.triangles[tri];
                    P0 = mesh.positions[tv.x], P1 = mesh.positions[tv.y], P2 = mesh.positions[tv.z];
                    if (c.normals) N0 = mesh.normals[tv.x], N1 = mesh.normals[tv.y], N2 = mesh.normals[tv.z];
                    faceN = glm::cross(P1 - P0, P2 - P0);
                    if (c.masked) m0 = mesh.mask[tv.x], m1 = mesh.mask[tv.y], m2 = mesh.mask[tv.z];
                }
                if (lastHidden) return;
                const float b1 = float(ub1) / 65535.0f, b2 = float(ub2) / 65535.0f;
                const glm::vec3 b(1.0f - b1 - b2, b1, b2);
                const glm::vec3 P = P0 * b.x + P1 * b.y + P2 * b.z;
                for (const DabMirror& mi : c.mirrors) {
                    const glm::vec3 o = P - mi.center;
                    const float d2 = glm::dot(o, o);
                    if (d2 >= c.r2) continue;
                    const glm::vec3 N = c.normals ? N0 * b.x + N1 * b.y + N2 * b.z : faceN;
                    if (glm::dot(N, mi.viewDir) > 0.0f) continue;
                    const float f = c.useAlpha
                        ? c.p.alpha->stamp(glm::dot(o, mi.aRight) / c.r, glm::dot(o, mi.aUp) / c.r, c.p.focal)
                        : brushFalloff(std::sqrt(d2), c.r, c.p.focal);
                    const float wgt = f * c.s * (1.0f - std::clamp(m0 * b.x + m1 * b.y + m2 * b.z, 0.0f, 1.0f));
                    if (wgt <= 0.0f) continue;
                    if (!rec) rec = &tile(ti, c.target, w, h, c.tex);
                    Tile& t = *rec;
                    if (t.stamp[li] == mi.stamp) continue;
                    t.stamp[li] = mi.stamp;
                    float& acc = t.coverage[li];
                    acc += std::min(wgt, 1.0f) * (1.0f - acc);
                    paint(t, li, x, y, acc, std::min(wgt, 1.0f));
                    res.lo = glm::min(res.lo, glm::ivec2(x, y));
                    res.hi = glm::max(res.hi, glm::ivec2(x + 1, y + 1));
                    ++res.changed;
                }
        };
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) {
                const size_t li = size_t(y - y0) * kTextureTile + size_t(x - x0);
                const uint32_t tri = map.tri[li];
                if (tri == kNoTri) continue;
                texel(x, y, li, tri, map.bary[li * 2], map.bary[li * 2 + 1]);
                for (; extra < map.extras.size() && map.extras[extra].li <= li; ++extra)
                    if (map.extras[extra].li == li)
                        texel(x, y, li, map.extras[extra].tri, map.extras[extra].b1, map.extras[extra].b2);
            }
        if (composite && res.changed && !c.tex.layers.empty() && c.tex.base.size() == c.tex.pixels.size())
            for (int y = res.lo.y; y < res.hi.y; ++y)
                for (int x = res.lo.x; x < res.hi.x; ++x) {
                    const size_t i = size_t(y) * size_t(w) + size_t(x);
                    compositeTexel(c.tex, i, &c.tex.pixels[i * 4]);
                }
    });
    size_t changed = 0;
    for (const Result& res : results)
        if (res.changed) {
            changed += res.changed;
            rects.push_back({res.lo, res.hi});
        }
    return changed;
}

// A dab in two passes: (1) per mirror, the triangles under the brush and the texel box each can reach, in a
// fixed order; (2) the texture's 16-row bands in parallel, each visiting its triangles in that same order. A
// texel lies in one band, so it sees exactly the writes it would get serially: the result doesn't depend on
// the thread count.
size_t TexturePainter::dab(Mesh& mesh, const BVH& bvh, const DabParams& p, const glm::vec3& color, Symmetry sym) {
    BrushMaterial m;
    m.color = color;
    m.channels = channelBit(Channel::BaseColor);
    return dab(mesh, bvh, p, m, sym);
}

size_t TexturePainter::dab(Mesh& mesh, const BVH& bvh, const DabParams& p, const BrushMaterial& material, Symmetry sym) {
    if (!active_ || p.radius <= 0.0f || !hasTexture(mesh)) return 0;
    PaintTexture& tex = mutableTexture(mesh);
    if (!textureLayerEditable(tex, layer_) || (layer_ >= 0 && layer_ >= int(tex.layers.size()))) return 0;
    std::vector<uint8_t>& target = tex.target(layer_);
    const bool onLayer = layer_ >= 0;
    const glm::vec3 color = material.color;
    // Erasing the Base with a brush that paints colour clears every channel the stroke began with (the App begins an
    // erase stroke with all enabled channels): a true erase leaves no metal or roughness under the white.
    const bool eraseBase = p.invert && layer_ < 0 && (material.channels & 1u);
    const uint32_t painted = eraseBase ? channels_ : channels_ & material.channels;
    const bool paintColor = painted & 1u;
    // The material channels this dab writes, with the brush's value and the channel's default (for erasing).
    struct ChanJob {
        int c, n, bits, tb;
        bool normal;
        float val[4], def[4];
    };
    std::vector<ChanJob> jobs;
    for (int c = 1; c < kChannelCount; ++c) {
        if (!(painted & (1u << c)) || !channelTarget(tex, c)) continue;
        const ChannelFormat& f = channelFormat(c);
        ChanJob j{c, f.components, f.bits, f.components * (f.bits == 16 ? 2 : 1) + (onLayer ? (f.bits == 16 ? 2 : 1) : 0),
                  c == int(Channel::Normal), {}, {}};
        const std::array<float, 4> v = material.encoded(Channel(c));
        for (int k = 0; k < 4; ++k) j.val[k] = v[size_t(k)], j.def[k] = f.defaultValue[size_t(k)];
        jobs.push_back(j);
    }
    if (!paintColor && jobs.empty()) return 0;
    const int w = tex.width, h = tex.height;
    const float s = std::clamp(p.strength, 0.0f, 1.0f) * std::clamp(p.pressure, 0.0f, 1.0f);
    if (s <= 0.0f) return 0;
    const bool useAlpha = p.alpha && !p.alpha->empty();
    const bool masked = mesh.hasMask();
    const bool normals = mesh.normals.size() == mesh.vertexCount();
    const float r = p.radius, r2 = r * r;

    using Mirror = DabMirror;
    std::vector<Mirror> mirrors;
    for (const SymCopy& m : Sculptor::copies(sym)) {
        Mirror mi;
        mi.center = m.point(p.center);
        mi.viewDir = m.dir(p.viewDir);
        // The alpha's frame on the view plane (as recipe brushes orient it).
        glm::vec3 aUp = m.dir(p.alphaUp);
        aUp -= mi.viewDir * glm::dot(aUp, mi.viewDir);
        mi.aUp = glm::length(aUp) > 1e-6f ? glm::normalize(aUp) : glm::vec3(0, 1, 0);
        mi.aRight = glm::cross(mi.aUp, -mi.viewDir);
        mi.stamp = ++dab_;
        mirrors.push_back(mi);
    }
    // Dense meshes: texel tiles instead of triangles (dabTiles).
    if (useTilePath(mesh, tex)) {
        const DabContext ctx{mesh, bvh, p, tex, target, s, useAlpha, masked, normals, r, r2, mirrors};
        std::vector<std::pair<glm::ivec2, glm::ivec2>> rects;
        const size_t changed = dabTiles(ctx, [&](Tile& t, size_t li, int x, int y, float acc, float) {
            if (paintColor)
                paintTexel(&target[(size_t(y) * size_t(w) + size_t(x)) * 4], &t.original[li * 4], onLayer, color, acc, p.invert, p.paintBlend);
            for (const ChanJob& j : jobs) {
                const ChannelTile& ct = t.channels[size_t(j.c)];
                paintChannelTexel(ct.texels + li * size_t(j.tb), ct.origTexels + li * size_t(ct.origStride), j.n, j.bits,
                                  onLayer, j.val, j.def, acc, p.invert, j.normal);
            }
        }, paintColor, rects);
        for (const auto& [lo, hi] : rects) {
            if (!tex.layers.empty())
                for (const ChanJob& j : jobs) compositeChannel(tex, Channel(j.c), lo.x, lo.y, hi.x, hi.y);
            tex.markDirty(lo.x, lo.y, hi.x, hi.y);
        }
        return changed;
    }
    dabTris_.clear();
    for (int mirror = 0; mirror < int(mirrors.size()); ++mirror) {
        const Mirror& mi = mirrors[size_t(mirror)];
        bvh.queryTriangles(mesh, mi.center, r, tris_);
        for (uint32_t ti : tris_) {
            if (mesh.triangleHidden(ti)) continue;
            const glm::uvec3& tv = mesh.triangles[ti];
            const TriSetup su(mesh.uvs[size_t(ti) * 3], mesh.uvs[size_t(ti) * 3 + 1], mesh.uvs[size_t(ti) * 3 + 2], w, h);
            if (!su.valid) continue;
            const glm::vec3 P0 = mesh.positions[tv.x], P1 = mesh.positions[tv.y], P2 = mesh.positions[tv.z];
            // Only the texels whose 3D point can be inside the sphere: the affine texel -> 3D map turns the
            // sphere into an ellipse in texel space; clip to its bounding box.
            const glm::vec2 e1 = su.t[1] - su.t[0], e2 = su.t[2] - su.t[0];
            const float det = e1.x * e2.y - e1.y * e2.x;
            if (std::abs(det) < 1e-12f) continue;
            // A = [P1-P0, P2-P0] * inverse([e1 e2]): columns are d(3D)/dx and d(3D)/dy.
            const glm::vec3 q1 = P1 - P0, q2 = P2 - P0;
            const glm::vec3 Ax = (q1 * e2.y - q2 * e1.y) / det, Ay = (q2 * e1.x - q1 * e2.x) / det;
            const float mxx = glm::dot(Ax, Ax), mxy = glm::dot(Ax, Ay), myy = glm::dot(Ay, Ay);
            const float mdet = mxx * myy - mxy * mxy;
            DabTri d{ti, mirror, 0, 0, w - 1, h - 1};
            if (mdet > 1e-30f) {
                const glm::vec3 rel = mi.center - P0;
                const float bx = glm::dot(Ax, rel), by = glm::dot(Ay, rel);
                const float dx = (myy * bx - mxy * by) / mdet, dy = (mxx * by - mxy * bx) / mdet;
                const glm::vec3 closest = P0 + Ax * dx + Ay * dy;
                const float k = r2 - glm::dot(closest - mi.center, closest - mi.center);
                if (k < 0.0f) continue;
                const float hx = std::sqrt(k * myy / mdet), hy = std::sqrt(k * mxx / mdet);
                const glm::vec2 c = su.t[0] + glm::vec2(dx, dy);
                d.x0 = int(std::floor(c.x - hx)) - kTextureGutter - 1;
                d.x1 = int(std::ceil(c.x + hx)) + kTextureGutter + 1;
                d.y0 = int(std::floor(c.y - hy)) - kTextureGutter - 1;
                d.y1 = int(std::ceil(c.y + hy)) + kTextureGutter + 1;
            }
            // The triangle's own texel box (with the gutter) limits it too.
            int bx0, by0, bx1, by1;
            su.bounds(w, h, kTextureGutter, bx0, by0, bx1, by1);
            d.x0 = std::max(d.x0, bx0), d.y0 = std::max(d.y0, by0), d.x1 = std::min(d.x1, bx1), d.y1 = std::min(d.y1, by1);
            if (d.x0 > d.x1 || d.y0 > d.y1) continue;
            dabTris_.push_back(d);
        }
    }
    if (dabTris_.empty()) return 0;

    // Bucket the triangles by band (keeping their order), then paint the bands that have any.
    constexpr int kBandRows = 16; // small enough that one dab makes plenty of jobs
    const int bandCount = (h + kBandRows - 1) / kBandRows;
    bandTris_.resize(size_t(bandCount));
    for (auto& b : bandTris_) b.clear();
    for (uint32_t i = 0; i < uint32_t(dabTris_.size()); ++i)
        for (int band = dabTris_[i].y0 / kBandRows; band <= dabTris_[i].y1 / kBandRows; ++band)
            bandTris_[size_t(band)].push_back(i);
    std::vector<int> bands;
    for (int band = 0; band < bandCount; ++band)
        if (!bandTris_[size_t(band)].empty()) bands.push_back(band);
    struct BandResult {
        glm::ivec2 lo{INT32_MAX}, hi{INT32_MIN};
        size_t changed = 0;
    };
    std::vector<BandResult> results(bands.size());

    ThreadPool::shared().run(bands.size(), [&](size_t job) {
        const int band = bands[job];
        const int by0 = band * kBandRows, by1 = std::min(h, by0 + kBandRows) - 1;
        BandResult& res = results[job];
        for (uint32_t di : bandTris_[size_t(band)]) {
            const DabTri& d = dabTris_[di];
            const Mirror& mi = mirrors[size_t(d.mirror)];
            const glm::uvec3& tv = mesh.triangles[d.tri];
            const TriSetup su(mesh.uvs[size_t(d.tri) * 3], mesh.uvs[size_t(d.tri) * 3 + 1], mesh.uvs[size_t(d.tri) * 3 + 2], w, h);
            const glm::vec3 P0 = mesh.positions[tv.x], P1 = mesh.positions[tv.y], P2 = mesh.positions[tv.z];
            const float m0 = masked ? mesh.mask[tv.x] : 0.0f, m1 = masked ? mesh.mask[tv.y] : 0.0f,
                        m2 = masked ? mesh.mask[tv.z] : 0.0f;
            const glm::vec3 N0 = normals ? mesh.normals[tv.x] : glm::vec3(0), N1 = normals ? mesh.normals[tv.y] : glm::vec3(0),
                            N2 = normals ? mesh.normals[tv.z] : glm::vec3(0);
            const glm::vec3 faceN = glm::cross(P1 - P0, P2 - P0);
            Tile* cached = nullptr;
            uint32_t cachedIndex = UINT32_MAX;
            visitTriangle(su, w, h, kTextureGutter, &tex, d.x0, std::max(d.y0, by0), d.x1, std::min(d.y1, by1),
                          [&](int x, int y, const glm::vec3& b, bool) {
                const glm::vec3 P = P0 * b.x + P1 * b.y + P2 * b.z;
                const glm::vec3 o = P - mi.center;
                const float d2 = glm::dot(o, o);
                if (d2 >= r2) return;
                // Front faces only: never paint through to the far side.
                const glm::vec3 N = normals ? N0 * b.x + N1 * b.y + N2 * b.z : faceN;
                if (glm::dot(N, mi.viewDir) > 0.0f) return;
                const float f = useAlpha ? p.alpha->stamp(glm::dot(o, mi.aRight) / r, glm::dot(o, mi.aUp) / r, p.focal)
                                         : brushFalloff(std::sqrt(d2), r, p.focal);
                const float wgt = f * s * (1.0f - std::clamp(m0 * b.x + m1 * b.y + m2 * b.z, 0.0f, 1.0f));
                if (wgt <= 0.0f) return;
                const uint32_t ti2 = uint32_t(y / kTextureTile) * uint32_t(tilesX_) + uint32_t(x / kTextureTile);
                if (ti2 != cachedIndex) {
                    cached = &tile(ti2, target, w, h, tex);
                    cachedIndex = ti2;
                }
                Tile& t = *cached;
                const size_t li = size_t(y % kTextureTile) * kTextureTile + size_t(x % kTextureTile);
                if (t.stamp[li] == mi.stamp) return; // one write per texel per dab (shared edges, overlapping UVs)
                t.stamp[li] = mi.stamp;
                float& acc = t.coverage[li];
                acc += std::min(wgt, 1.0f) * (1.0f - acc);
                if (paintColor)
                    paintTexel(&target[(size_t(y) * size_t(w) + size_t(x)) * 4], &t.original[li * 4], onLayer, color, acc, p.invert, p.paintBlend);
                for (const ChanJob& j : jobs) {
                    const ChannelTile& ct = t.channels[size_t(j.c)];
                    paintChannelTexel(ct.texels + li * size_t(j.tb), ct.origTexels + li * size_t(ct.origStride), j.n, j.bits,
                                      onLayer, j.val, j.def, acc, p.invert, j.normal);
                }
                res.lo = glm::min(res.lo, glm::ivec2(x, y));
                res.hi = glm::max(res.hi, glm::ivec2(x + 1, y + 1));
                ++res.changed;
            });
        }
        // With layers, the band recomposites its own changed rows (in parallel with the other bands).
        if (paintColor && res.changed && !tex.layers.empty() && tex.base.size() == tex.pixels.size())
            for (int y = res.lo.y; y < res.hi.y; ++y)
                for (int x = res.lo.x; x < res.hi.x; ++x) {
                    const size_t i = size_t(y) * size_t(w) + size_t(x);
                    compositeTexel(tex, i, &tex.pixels[i * 4]);
                }
    });

    size_t changed = 0;
    for (const BandResult& res : results)
        if (res.changed) {
            changed += res.changed;
            if (!tex.layers.empty())
                for (const ChanJob& j : jobs) compositeChannel(tex, Channel(j.c), res.lo.x, res.lo.y, res.hi.x, res.hi.y);
            tex.markDirty(res.lo.x, res.lo.y, res.hi.x, res.hi.y);
        }
    return changed;
}

// A tile's window for smoothDab, geometry only (no colour): for each UV island that reaches the tile or its gutter ring, the
// texels its blur reads and the tile-and-ring texels it writes.
constexpr int kSmoothC = 5; // the blur's channels: r, g, b (x alpha), alpha, 1
struct SmoothIsland {
    uint32_t island = 0;
    int ki = 1;                 // its radius in texels
    int rx0 = 0, ry0 = 0, rw = 0, rh = 0; // its region in window coordinates
    std::vector<int32_t> src;   // per region texel: the image texel (y * w + x) it reads, -1 none: the island's own, the
                                // padding past its borders (the surface across the seam) and the corner wedges (the nearest)
    std::vector<uint16_t> outs; // window index (j * n + i) of its texels in the tile and its gutter ring
    // Tangent frames: a texel read from the surface across a seam lies in the other island's UV frame. frame[r] is 0 (this
    // island's own frame) or an index into `frames`, the 2D map (rotation, or a reflection for a mirrored island) from that
    // island's UV directions to this one's: what turns a tangent-space Normal's x, y into this island's frame.
    std::vector<uint16_t> frame;
    std::vector<glm::mat2> frames; // [0] is the identity
};
struct SmoothWindow {
    std::vector<SmoothIsland> islands;
    std::vector<int32_t> gutter; // per tile texel: the ring index ((j + kG) * wt + i + kG) of the island texel whose blur it
                                 // takes (itself when it is one), -1 none
};
constexpr int kSmoothMaxWindows = 1200;
constexpr int kSmoothBuildsPerDab = 64; // tile windows one dab may build (the rest wait for the next dabs, which overlap it)

static std::shared_ptr<SmoothWindow> buildSmoothWindow(const Mesh& mesh, const SmoothTopo& topo, const UvTileIndex& uvIndex, int w,
                                                       int h, int tx, int ty, int k, const std::vector<uint8_t>& islandK) {
    constexpr int kT = kTextureTile;
    constexpr int kG = kTextureGutter + 1; // the gutter ring around the tile (padding texels read by filtering)
    const float fw = float(w), fh = float(h);
    const int x0 = tx * kT, y0 = ty * kT;
    const int n = kT + 2 * k, lx0 = x0 - k, ly0 = y0 - k;
    const glm::vec2 winLo{float(lx0), float(ly0)}, winHi{float(lx0 + n), float(ly0 + n)};
    struct Border {
        uint32_t island;
        glm::vec2 a, e, nOut;  // the edge in texels (from a, by e), unit normal pointing out of its triangle
        glm::vec2 pa, pe, nIn; // the triangle across: the same edge, unit normal pointing into it
        float scale;           // its length over this one's
        glm::mat2 toThis;      // the triangle across's UV directions -> this one's (maps pe / |pe| to e / |e|, nIn to nOut)
    };
    // The island of each texel around the tile (0: none), rasterised from the UV bins of the tiles around it, and the island
    // borders there (each edge whose other triangle has other UVs for the same two vertices).
    thread_local std::vector<uint32_t> id; // (scratch kept per thread: a window is built on every core at once)
    thread_local std::vector<Border> borders;
    id.assign(size_t(n) * size_t(n), 0);
    borders.clear();
    for (int by = std::max(ty - 1, 0); by <= std::min(ty + 1, uvIndex.tilesY - 1); ++by)
        for (int bx = std::max(tx - 1, 0); bx <= std::min(tx + 1, uvIndex.tilesX - 1); ++bx) {
            const size_t bin = size_t(by) * size_t(uvIndex.tilesX) + size_t(bx);
            for (uint32_t b = uvIndex.binStart[bin]; b < uvIndex.binStart[bin + 1]; ++b) {
                const uint32_t tri = uvIndex.bins[b];
                const uint8_t* tt = &uvIndex.triTiles[size_t(tri) * 4]; // the tiles it covers: x0, y0, x1, y1
                if (bx != std::max(int(tt[0]), tx - 1) || by != std::max(int(tt[1]), ty - 1)) continue; // (once, from its first bin here)
                {   // (a triangle that cannot reach the window: no need to set it up)
                    const glm::vec2 u0 = mesh.uvs[size_t(tri) * 3] * glm::vec2(fw, fh), u1 = mesh.uvs[size_t(tri) * 3 + 1] * glm::vec2(fw, fh),
                                    u2 = mesh.uvs[size_t(tri) * 3 + 2] * glm::vec2(fw, fh);
                    if (std::max({u0.x, u1.x, u2.x}) < winLo.x - 1.0f || std::min({u0.x, u1.x, u2.x}) > winHi.x + 1.0f ||
                        std::max({u0.y, u1.y, u2.y}) < winLo.y - 1.0f || std::min({u0.y, u1.y, u2.y}) > winHi.y + 1.0f)
                        continue;
                }
                const TriSetup su(mesh.uvs[size_t(tri) * 3], mesh.uvs[size_t(tri) * 3 + 1], mesh.uvs[size_t(tri) * 3 + 2], w, h);
                visitTriangle(su, w, h, 0, nullptr, lx0, ly0, lx0 + n - 1, ly0 + n - 1, [&](int x, int y, const glm::vec3&, bool) {
                    id[size_t(y - ly0) * size_t(n) + size_t(x - lx0)] = topo.island[tri];
                });
                const glm::uvec3 tv = mesh.triangles[tri];
                for (int c = 0; c < 3; ++c) {
                    const uint32_t other = topo.partner[size_t(tri) * 3 + size_t(c)]; // the triangle across the border
                    if (other == UINT32_MAX) continue; // inside the island, or an open edge: nothing continues there
                    const uint32_t va = tv[c], vb = tv[(c + 1) % 3];
                    const glm::vec2 ua = mesh.uvs[size_t(tri) * 3 + size_t(c)] * glm::vec2(fw, fh),
                                    ub = mesh.uvs[size_t(tri) * 3 + size_t((c + 1) % 3)] * glm::vec2(fw, fh);
                    if (glm::max(ua, ub).x < winLo.x || glm::min(ua, ub).x > winHi.x || glm::max(ua, ub).y < winLo.y ||
                        glm::min(ua, ub).y > winHi.y)
                        continue; // (an edge off the window)
                    const glm::uvec3 ov = mesh.triangles[other];
                    int ia = 0, ib = 0;
                    for (int c2 = 0; c2 < 3; ++c2) {
                        if (ov[c2] == va) ia = c2;
                        if (ov[c2] == vb) ib = c2;
                    }
                    if (ia == ib) continue;
                    const glm::vec2 pa = mesh.uvs[size_t(other) * 3 + size_t(ia)] * glm::vec2(fw, fh),
                                    pb = mesh.uvs[size_t(other) * 3 + size_t(ib)] * glm::vec2(fw, fh);
                    const glm::vec2 e = ub - ua, e2 = pb - pa;
                    const float len = glm::length(e), len2 = glm::length(e2);
                    if (len < 1e-3f || len2 < 1e-3f) continue;
                    const glm::vec2 third = mesh.uvs[size_t(tri) * 3 + size_t((c + 2) % 3)] * glm::vec2(fw, fh),
                                    third2 = mesh.uvs[size_t(other) * 3 + size_t(3 - ia - ib)] * glm::vec2(fw, fh);
                    glm::vec2 nOut = glm::vec2(-e.y, e.x) / len, nIn = glm::vec2(-e2.y, e2.x) / len2;
                    if (glm::dot(nOut, third - ua) > 0.0f) nOut = -nOut;
                    if (glm::dot(nIn, third2 - pa) < 0.0f) nIn = -nIn;
                    const glm::mat2 mine(e / len, nOut), theirs(e2 / len2, nIn); // (columns: along the edge, out of the triangle)
                    borders.push_back({topo.island[tri], ua, e, nOut, pa, e2, nIn, len2 / len, mine * glm::transpose(theirs)});
                }
            }
        }
    // Each island's box in the tile and its gutter ring (window coordinates): its work stays inside that box grown by its radius.
    thread_local std::vector<uint32_t> islands;
    islands.clear();
    for (int j = k - kG; j < k + kT + kG; ++j)
        for (int i = k - kG; i < k + kT + kG; ++i) islands.push_back(id[size_t(j) * size_t(n) + size_t(i)]);
    std::sort(islands.begin(), islands.end());
    islands.erase(std::unique(islands.begin(), islands.end()), islands.end());
    struct Box {
        int x0 = INT32_MAX, y0 = INT32_MAX, x1 = -1, y1 = -1;
    };
    std::vector<Box> boxes(islands.size());
    for (int j = k - kG; j < k + kT + kG; ++j)
        for (int i = k - kG; i < k + kT + kG; ++i) {
            const uint32_t v = id[size_t(j) * size_t(n) + size_t(i)];
            if (!v) continue;
            Box& bx = boxes[size_t(std::lower_bound(islands.begin(), islands.end(), v) - islands.begin())];
            bx.x0 = std::min(bx.x0, i), bx.y0 = std::min(bx.y0, j), bx.x1 = std::max(bx.x1, i), bx.y1 = std::max(bx.y1, j);
        }
    auto win = std::make_shared<SmoothWindow>();
    thread_local std::vector<float> nearest;
    thread_local std::vector<uint8_t> have;
    thread_local std::vector<int> sx, sy;
    for (size_t ii = 0; ii < islands.size(); ++ii) {
        const uint32_t island = islands[ii];
        if (!island || boxes[ii].x1 < 0) continue;
        SmoothIsland si;
        si.island = island;
        const int ki = si.ki = islandK[island];
        si.rx0 = std::max(0, boxes[ii].x0 - ki - 1), si.ry0 = std::max(0, boxes[ii].y0 - ki - 1);
        const int rx1 = std::min(n - 1, boxes[ii].x1 + ki + 1), ry1 = std::min(n - 1, boxes[ii].y1 + ki + 1);
        si.rw = rx1 - si.rx0 + 1, si.rh = ry1 - si.ry0 + 1;
        const int rx0 = si.rx0, ry0 = si.ry0, rw = si.rw, rh = si.rh;
        auto at2 = [&](int i, int j) { return size_t(j - ry0) * size_t(rw) + size_t(i - rx0); }; // window -> region index
        si.src.assign(size_t(rw) * size_t(rh), -1);
        si.frame.assign(si.src.size(), uint16_t(0));
        si.frames.assign(1, glm::mat2(1.0f));
        have.assign(size_t(rw) * size_t(rh), uint8_t(0));
        nearest.assign(size_t(rw) * size_t(rh), 1e9f);
        for (int j = ry0; j <= ry1; ++j)
            for (int i = rx0; i <= rx1; ++i) {
                const int x = lx0 + i, y = ly0 + j;
                if (id[size_t(j) * size_t(n) + size_t(i)] != island || x < 0 || y < 0 || x >= w || y >= h) continue;
                si.src[at2(i, j)] = y * w + x;
                have[at2(i, j)] = 1;
            }
        for (const Border& bd : borders) { // the padding: texels out to ki past this island's borders
            if (bd.island != island) continue;
            uint16_t frameId = 0; // (made when the border claims its first texel)
            const float len = glm::length(bd.e), inv = 1.0f / (len * len);
            const glm::vec2 lo = glm::min(bd.a, bd.a + bd.e) - glm::vec2(float(ki) + 1.0f),
                            hi = glm::max(bd.a, bd.a + bd.e) + glm::vec2(float(ki) + 1.0f);
            const int bx0 = std::max(int(std::floor(lo.x)), lx0 + rx0), by0 = std::max(int(std::floor(lo.y)), ly0 + ry0),
                      bx1 = std::min(int(std::ceil(hi.x)), lx0 + rx1), by1 = std::min(int(std::ceil(hi.y)), ly0 + ry1);
            for (int y = by0; y <= by1; ++y)
                for (int x = bx0; x <= bx1; ++x) {
                    if (x < 0 || y < 0 || x >= w || y >= h) continue;
                    const size_t li = at2(x - lx0, y - ly0);
                    if (id[size_t(y - ly0) * size_t(n) + size_t(x - lx0)] == island) continue; // (the island's own texel)
                    const glm::vec2 rel = glm::vec2(float(x) + 0.5f, float(y) + 0.5f) - bd.a;
                    const float d = glm::dot(rel, bd.nOut); // texels outside the edge
                    const float t = glm::dot(rel, bd.e) * inv; // along it
                    if (d <= 0.0f || d > float(ki) + 0.5f || t < -0.001f || t > 1.001f) continue;
                    if (d >= nearest[li]) continue; // the nearest border edge claims the texel
                    nearest[li] = d;
                    const glm::vec2 q = bd.pa + bd.pe * t + bd.nIn * (d * bd.scale);
                    si.src[li] = std::clamp(int(std::floor(q.y)), 0, h - 1) * w + std::clamp(int(std::floor(q.x)), 0, w - 1);
                    if (!frameId && si.frames.size() < 65535) frameId = uint16_t(si.frames.size()), si.frames.push_back(bd.toThis);
                    si.frame[li] = frameId;
                    have[li] = 1;
                }
        }
        // The wedges past a corner of the island (no edge's span reaches them): the nearest texel that has a colour.
        sx.assign(si.src.size(), -1), sy.assign(si.src.size(), 0); // the nearest filled texel's region coordinates
        for (int j = 0; j < rh; ++j)
            for (int i = 0; i < rw; ++i)
                if (have[size_t(j) * size_t(rw) + size_t(i)]) sx[size_t(j) * size_t(rw) + size_t(i)] = i, sy[size_t(j) * size_t(rw) + size_t(i)] = j;
        auto relaxFill = [&](int i, int j, int ni, int nj) {
            if (ni < 0 || nj < 0 || ni >= rw || nj >= rh) return;
            const size_t me = size_t(j) * size_t(rw) + size_t(i), nb = size_t(nj) * size_t(rw) + size_t(ni);
            if (sx[nb] < 0) return;
            const int dn = (i - sx[nb]) * (i - sx[nb]) + (j - sy[nb]) * (j - sy[nb]);
            if (sx[me] < 0 || dn < (i - sx[me]) * (i - sx[me]) + (j - sy[me]) * (j - sy[me])) sx[me] = sx[nb], sy[me] = sy[nb];
        };
        for (int j = 0; j < rh; ++j)
            for (int i = 0; i < rw; ++i) relaxFill(i, j, i - 1, j), relaxFill(i, j, i - 1, j - 1), relaxFill(i, j, i, j - 1), relaxFill(i, j, i + 1, j - 1);
        for (int j = rh - 1; j >= 0; --j)
            for (int i = rw - 1; i >= 0; --i) relaxFill(i, j, i + 1, j), relaxFill(i, j, i + 1, j + 1), relaxFill(i, j, i, j + 1), relaxFill(i, j, i - 1, j + 1);
        for (int j = 0; j < rh; ++j)
            for (int i = 0; i < rw; ++i) {
                const size_t me = size_t(j) * size_t(rw) + size_t(i);
                if (have[me] || sx[me] < 0 || id[size_t(j + ry0) * size_t(n) + size_t(i + rx0)] == island) continue;
                if ((i - sx[me]) * (i - sx[me]) + (j - sy[me]) * (j - sy[me]) > (ki + 1) * (ki + 1)) continue;
                const int x = lx0 + rx0 + i, y = ly0 + ry0 + j;
                if (x < 0 || y < 0 || x >= w || y >= h) continue;
                si.src[me] = si.src[size_t(sy[me]) * size_t(rw) + size_t(sx[me])];
                si.frame[me] = si.frame[size_t(sy[me]) * size_t(rw) + size_t(sx[me])];
            }
        for (int j = k - kG; j < k + kT + kG; ++j) // the texels of the island this window writes
            for (int i = k - kG; i < k + kT + kG; ++i)
                if (id[size_t(j) * size_t(n) + size_t(i)] == island) si.outs.push_back(uint16_t(j * n + i));
        win->islands.push_back(std::move(si));
    }
    // A texel of the tile that is on no island (the gutter) takes the blur of the nearest island texel in the ring (a sweep
    // that carries each texel's nearest island texel along).
    const int wt = kT + 2 * kG;
    thread_local std::vector<int> gx, gy;
    gx.assign(size_t(wt) * size_t(wt), -1), gy.assign(size_t(wt) * size_t(wt), 0);
    for (int j = 0; j < wt; ++j)
        for (int i = 0; i < wt; ++i)
            if (id[size_t(j + k - kG) * size_t(n) + size_t(i + k - kG)]) gx[size_t(j) * size_t(wt) + size_t(i)] = i, gy[size_t(j) * size_t(wt) + size_t(i)] = j;
    auto relaxG = [&](int i, int j, int ni, int nj) {
        if (ni < 0 || nj < 0 || ni >= wt || nj >= wt) return;
        const size_t me = size_t(j) * size_t(wt) + size_t(i), nb = size_t(nj) * size_t(wt) + size_t(ni);
        if (gx[nb] < 0) return;
        const int dn = (i - gx[nb]) * (i - gx[nb]) + (j - gy[nb]) * (j - gy[nb]);
        if (gx[me] < 0 || dn < (i - gx[me]) * (i - gx[me]) + (j - gy[me]) * (j - gy[me])) gx[me] = gx[nb], gy[me] = gy[nb];
    };
    for (int j = 0; j < wt; ++j)
        for (int i = 0; i < wt; ++i) relaxG(i, j, i - 1, j), relaxG(i, j, i - 1, j - 1), relaxG(i, j, i, j - 1), relaxG(i, j, i + 1, j - 1);
    for (int j = wt - 1; j >= 0; --j)
        for (int i = wt - 1; i >= 0; --i) relaxG(i, j, i + 1, j), relaxG(i, j, i + 1, j + 1), relaxG(i, j, i, j + 1), relaxG(i, j, i - 1, j + 1);
    win->gutter.assign(size_t(kT) * size_t(kT), -1);
    for (int j = 0; j < kT; ++j)
        for (int i = 0; i < kT; ++i) {
            const size_t me = size_t(j + kG) * size_t(wt) + size_t(i + kG);
            if (gx[me] < 0 || std::abs(gx[me] - (i + kG)) > kG || std::abs(gy[me] - (j + kG)) > kG) continue;
            win->gutter[size_t(j) * size_t(kT) + size_t(i)] = gy[me] * wt + gx[me];
        }
    return win;
}

size_t TexturePainter::smoothDab(Mesh& mesh, const BVH& bvh, const DabParams& p, Symmetry sym) {
    if (!active_ || p.radius <= 0.0f || !hasTexture(mesh)) return 0;
    PaintTexture& tex = mutableTexture(mesh);
    if (!textureLayerEditable(tex, layer_) || (layer_ >= 0 && layer_ >= int(tex.layers.size()))) return 0;
    const int w = tex.width, h = tex.height;
    const float s = std::clamp(p.strength, 0.0f, 1.0f) * std::clamp(p.pressure, 0.0f, 1.0f);
    if (s <= 0.0f || !useTilePath(mesh, tex, true)) return 0; // (textures over 256 tiles a side: no smooth colour)
    if (!tex.uvIndex) return 0;
    std::vector<uint8_t>& target = tex.target(layer_);
    const bool onLayer = layer_ >= 0;
    const bool useAlpha = p.alpha && !p.alpha->empty();
    std::vector<DabMirror> mirrors;
    for (const SymCopy& m : Sculptor::copies(sym)) {
        DabMirror mi;
        mi.center = m.point(p.center);
        mi.viewDir = m.dir(p.viewDir);
        glm::vec3 aUp = m.dir(p.alphaUp);
        aUp -= mi.viewDir * glm::dot(aUp, mi.viewDir);
        mi.aUp = glm::length(aUp) > 1e-6f ? glm::normalize(aUp) : glm::vec3(0, 1, 0);
        mi.aRight = glm::cross(mi.aUp, -mi.viewDir);
        mi.stamp = ++dab_;
        mirrors.push_back(mi);
    }
    const DabContext ctx{mesh, bvh, p, tex, target, s, useAlpha, mesh.hasMask(), mesh.normals.size() == mesh.vertexCount(),
                         p.radius, p.radius * p.radius, mirrors};
    // The blur's reach: the mesh's mean triangle edge (what a vertex's ring averages over), the same on every chart, so its
    // radius in texels follows each UV island's texel size. Worked out once a stroke (the positions as the stroke starts).
    if (smoothRadius_ <= 0) {
        smoothTopo_ = cachedSmoothTopo(mesh, w, h);
        const SmoothTopo& topo = *smoothTopo_;
        uint32_t islands = 0;
        for (uint32_t id : topo.island) islands = std::max(islands, id);
        std::vector<double> area3(size_t(islands) + 1, 0.0), areaUv(size_t(islands) + 1, 0.0);
        double total3 = 0.0;
        for (size_t t = 0; t < mesh.triangleCount(); ++t) {
            const glm::uvec3 tv = mesh.triangles[t];
            const double a3 = 0.5 * double(glm::length(glm::cross(mesh.positions[tv.y] - mesh.positions[tv.x], mesh.positions[tv.z] - mesh.positions[tv.x])));
            const glm::vec2 a = mesh.uvs[t * 3], b = mesh.uvs[t * 3 + 1], c = mesh.uvs[t * 3 + 2];
            const double au = 0.5 * std::abs(double((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y))) * double(w) * double(h);
            area3[topo.island[t]] += a3, areaUv[topo.island[t]] += au, total3 += a3;
        }
        const double reach = 1.5 * std::sqrt(total3 / double(std::max<size_t>(mesh.triangleCount(), 1))); // (scene units)
        smoothIslandK_.assign(size_t(islands) + 1, 1);
        int widest = 1;
        for (size_t i = 1; i < smoothIslandK_.size(); ++i) {
            if (area3[i] <= 0.0 || areaUv[i] <= 0.0) continue;
            const double texel = std::sqrt(area3[i] / areaUv[i]); // scene units per texel on this island
            smoothIslandK_[i] = uint8_t(std::clamp(int(std::lround(reach / texel)), 1, 16));
            widest = std::max(widest, int(smoothIslandK_[i]));
        }
        smoothRadius_ = widest;
        smoothKey_ = uint64_t(widest) * 0x9E3779B97F4A7C15ull;
        for (uint8_t kk : smoothIslandK_) smoothKey_ = (smoothKey_ ^ kk) * 1099511628211ull;
    }
    const int k = smoothRadius_ + kTextureGutter + 1; // (the window's halo: the widest radius, plus the gutter ring)
    constexpr int kT = kTextureTile;
    const UvTileIndex& uvIndex = *tex.uvIndex;
    // The planes this stroke smooths: Base Color (plane 0, colour x alpha) when it paints it, then every material channel it
    // paints (value x coverage), each blurred with the same windows. C = components + coverage + count.
    struct Plane {
        int c, n, bits, tb, C;
        bool srgb, normal;
        TileImage* img;
    };
    std::vector<Plane> planes;
    if (channels_ & 1u) planes.push_back({0, 3, 8, 4, kSmoothC, true, false, nullptr});
    for (int c = 1; c < kChannelCount; ++c) {
        TileImage* img = channelTarget(tex, c);
        if (!img) continue;
        const ChannelFormat& f = channelFormat(c);
        planes.push_back({c, f.components, f.bits, img->texelBytes(), f.components + 2, f.srgb, c == int(Channel::Normal), img});
    }
    if (planes.empty()) return 0;
    for (const Plane& pl : planes)
        if (smoothBlur_[size_t(pl.c)].size() != tiles_.size()) smoothBlur_[size_t(pl.c)].assign(tiles_.size(), {});
    const SmoothTopo& topo = *smoothTopo_;
    auto unitAt = [](const uint8_t* q, int comp, int bits) {
        if (bits == 16) {
            uint16_t u;
            std::memcpy(&u, q + comp * 2, 2);
            return float(u) * (1.0f / 65535.0f);
        }
        return float(q[comp]) * (1.0f / 255.0f);
    };
    auto putUnit = [](uint8_t* q, int comp, int bits, float v) {
        v = std::clamp(v, 0.0f, 1.0f);
        if (bits == 16) {
            const uint16_t u = uint16_t(v * 65535.0f + 0.5f);
            std::memcpy(q + comp * 2, &u, 2);
        } else {
            q[comp] = uint8_t(v * 255.0f + 0.5f);
        }
    };
    // Per reached tile, before any texel: the box average (radius of its island) of [value x alpha, alpha, 1] around every texel
    // of the tile, from the texels before the dab. A texel averages its own UV island's texels and, past the island's border,
    // the texels of the surface that continues on the other side (see buildSmoothWindow, which finds where those texels are
    // once per tile and layout). So a hard edge that runs across or along a seam smooths like anywhere else.
    const std::function<void(const std::vector<uint32_t>&)> prepare = [&](const std::vector<uint32_t>& reached) {
        {   // (what an earlier dab of the stroke left on tiles this dab does not reach goes; the others are reused)
            std::vector<uint8_t> reachedFlag(tiles_.size(), 0);
            for (uint32_t t : reached) reachedFlag[t] = 1;
            for (const Plane& pl : planes)
                for (size_t t = 0; t < tiles_.size(); ++t)
                    if (!reachedFlag[t] && !smoothBlur_[size_t(pl.c)][t].empty()) std::vector<float>().swap(smoothBlur_[size_t(pl.c)][t]);
        }
        if (topo.windowsKey != smoothKey_ || topo.windows.size() != tiles_.size()) { // (other radii or another texture size)
            topo.windows.assign(tiles_.size(), nullptr);
            topo.windowCount = 0;
            topo.windowsKey = smoothKey_;
        }
        // (which missing windows this dab builds: the first ones in tile order, so the result never depends on thread timing)
        std::vector<uint8_t> mayBuild(reached.size(), 0);
        for (size_t j = 0, missing = 0; j < reached.size(); ++j)
            if (!topo.windows[reached[j]] && missing++ < size_t(kSmoothBuildsPerDab)) mayBuild[j] = 1;
        ThreadPool::shared().run(reached.size(), [&](size_t job) {
            constexpr int kG = kTextureGutter + 1;
            const uint32_t ti = reached[job];
            const int tx = int(ti % uint32_t(tilesX_)), ty = int(ti / uint32_t(tilesX_));
            const int n = kT + 2 * k;
            std::shared_ptr<SmoothWindow> win = topo.windows[ti];
            if (!win) {
                // A fresh layout: building every window the brush reaches at once is a hitch (140 tiles for a big brush on a
                // head), so a dab builds a limited number and leaves the other tiles for the next dabs (they overlap).
                if (topo.windowCount.load() < kSmoothMaxWindows) {
                    if (!mayBuild[job]) return; // (this tile waits: smoothBlur_[..][ti] stays empty)
                    win = buildSmoothWindow(mesh, topo, uvIndex, w, h, tx, ty, k, smoothIslandK_);
                    topo.windows[ti] = win;
                    topo.windowCount.fetch_add(1);
                } else {
                    win = buildSmoothWindow(mesh, topo, uvIndex, w, h, tx, ty, k, smoothIslandK_); // (cache full: used for this dab only)
                }
            }
            const int wt = kT + 2 * kG; // the blur of the tile and its gutter ring, for the gutter texels to copy
            // (scratch kept per thread: only what is written is read, so nothing is zeroed that does not need to be)
            thread_local std::vector<float> wout, val;
            thread_local std::vector<double> sat;
            for (const Plane& pl : planes) {
                const int kC = pl.C;
                wout.resize(size_t(wt) * size_t(wt) * size_t(kC));
                for (const SmoothIsland& si : win->islands) {
                    const int ki = si.ki, rw = si.rw, rh = si.rh;
                    val.resize(size_t(rw) * size_t(rh) * size_t(kC));
                    for (size_t r = 0; r < si.src.size(); ++r) {
                        float* v = &val[r * size_t(kC)];
                        if (si.src[r] < 0) {
                            std::memset(v, 0, size_t(kC) * sizeof(float));
                            continue;
                        }
                        if (pl.c == 0) {
                            const uint8_t* np = &target[size_t(si.src[r]) * 4];
                            const float a = onLayer ? float(np[3]) / 255.0f : 1.0f; // a transparent texel lends no colour
                            const glm::vec3 c = linearRgb(np) * a;
                            v[0] = c.x, v[1] = c.y, v[2] = c.z, v[3] = a, v[4] = 1.0f;
                            continue;
                        }
                        uint8_t scratch[8];
                        const uint8_t* np = pl.img->texel(si.src[r] % w, si.src[r] / w, scratch);
                        const float a = onLayer ? unitAt(np, pl.n, pl.bits) : 1.0f;
                        float u[4];
                        for (int q = 0; q < pl.n; ++q) u[q] = unitAt(np, q, pl.bits);
                        if (pl.normal && pl.n == 3) { // the direction in this island's tangent frame
                            const glm::vec2 xy = si.frames[si.frame[r]] * glm::vec2(u[0] * 2.0f - 1.0f, u[1] * 2.0f - 1.0f);
                            v[0] = xy.x * a, v[1] = xy.y * a, v[2] = (u[2] * 2.0f - 1.0f) * a;
                        } else if (pl.srgb) {
                            for (int q = 0; q < pl.n; ++q) v[q] = linearOf(uint8_t(std::lround(u[q] * 255.0f))) * a;
                        } else {
                            for (int q = 0; q < pl.n; ++q) v[q] = u[q] * a;
                        }
                        v[pl.n] = a, v[pl.n + 1] = 1.0f;
                    }
                    // The summed-area table over the region (double: sums of thousands), then the box around each texel it writes.
                    const size_t stride = size_t(rw) + 1;
                    sat.resize(stride * (size_t(rh) + 1) * size_t(kC));
                    std::fill(sat.begin(), sat.begin() + std::ptrdiff_t(stride * size_t(kC)), 0.0); // (the table's first row and column are zero)
                    for (int j = 0; j < rh; ++j) std::fill_n(&sat[((size_t(j) + 1) * stride) * size_t(kC)], kC, 0.0);
                    for (int j = 0; j < rh; ++j)
                        for (int i = 0; i < rw; ++i)
                            for (int c = 0; c < kC; ++c)
                                sat[((size_t(j) + 1) * stride + size_t(i) + 1) * size_t(kC) + size_t(c)] =
                                    double(val[(size_t(j) * size_t(rw) + size_t(i)) * size_t(kC) + size_t(c)]) +
                                    sat[(size_t(j) * stride + size_t(i) + 1) * size_t(kC) + size_t(c)] +
                                    sat[((size_t(j) + 1) * stride + size_t(i)) * size_t(kC) + size_t(c)] -
                                    sat[(size_t(j) * stride + size_t(i)) * size_t(kC) + size_t(c)];
                    for (const uint16_t wi : si.outs) {
                        const int i = wi % n, j = wi / n;
                        const int ci = i - si.rx0, cj = j - si.ry0; // in the region
                        float* o = &wout[(size_t(j - k + kG) * size_t(wt) + size_t(i - k + kG)) * size_t(kC)];
                        for (int c = 0; c < kC; ++c) {
                            auto sum = [&](int jj, int ii) { return sat[(size_t(jj) * stride + size_t(ii)) * size_t(kC) + size_t(c)]; };
                            o[c] = float(sum(cj + ki + 1, ci + ki + 1) - sum(cj - ki, ci + ki + 1) - sum(cj + ki + 1, ci - ki) + sum(cj - ki, ci - ki));
                        }
                    }
                }
                std::vector<float>& out = smoothBlur_[size_t(pl.c)][ti];
                out.resize(size_t(kT) * size_t(kT) * size_t(kC));
                for (size_t t = 0; t < win->gutter.size(); ++t)
                    if (win->gutter[t] >= 0) std::memcpy(&out[t * size_t(kC)], &wout[size_t(win->gutter[t]) * size_t(kC)], size_t(kC) * sizeof(float));
                    else std::memset(&out[t * size_t(kC)], 0, size_t(kC) * sizeof(float)); // (no island within reach: nothing to blend)
            }
        });
    };
    // Pass 1 (tiles in parallel): every new texel from the blur of the texels before the dab; written in pass 2.
    std::vector<std::pair<glm::ivec2, glm::ivec2>> rects;
    dabTiles(ctx, [&](Tile& t, size_t li, int x, int y, float, float dabWeight) {
        const size_t tileIndex = size_t(y / kT) * size_t(tilesX_) + size_t(x / kT);
        const Plane& first = planes[0];
        const std::vector<float>& lead = smoothBlur_[size_t(first.c)][tileIndex];
        if (lead.empty()) return; // (its window is not built yet; every plane's is made together)
        if (lead[li * size_t(first.C) + size_t(first.C) - 1] <= 0.0f) return; // no island texel in reach
        const float wd = std::clamp(dabWeight, 0.0f, 1.0f);
        const size_t i = size_t(y) * size_t(w) + size_t(x);
        uint32_t packed = 0;
        for (const Plane& pl : planes) {
            const float* b = &smoothBlur_[size_t(pl.c)][tileIndex][li * size_t(pl.C)];
            const int n = pl.n;
            if (pl.c == 0) {
                const uint8_t* own = &target[i * 4];
                uint8_t out[4];
                const glm::vec3 avg = b[3] > 1e-6f ? glm::vec3(b[0], b[1], b[2]) / b[3] : linearRgb(own);
                if (!onLayer) {
                    putLinear(out, glm::mix(linearRgb(own), avg, wd));
                    out[3] = 255;
                } else {
                    const float a = float(own[3]) / 255.0f;
                    putLinear(out, a > 1e-6f ? glm::mix(linearRgb(own), avg, wd) : avg);
                    out[3] = unit8(glm::mix(a, b[3] / b[4], wd));
                }
                std::memcpy(&packed, out, 4);
                continue;
            }
            const uint8_t* own = t.channels[size_t(pl.c)].texels + li * size_t(pl.tb);
            const float a = onLayer ? unitAt(own, n, pl.bits) : 1.0f;
            float v[4];
            for (int q = 0; q < n; ++q) {
                float o = unitAt(own, q, pl.bits); // the texel, in the space the blur holds (a direction, linear light, or the value)
                if (pl.normal) o = o * 2.0f - 1.0f;
                else if (pl.srgb) o = linearOf(uint8_t(std::lround(o * 255.0f)));
                const float avg = b[n] > 1e-6f ? b[q] / b[n] : o;
                v[q] = onLayer && a <= 1e-6f ? avg : glm::mix(o, avg, wd);
            }
            uint8_t out[8] = {};
            if (pl.normal && n == 3) { // a blend of directions is shorter than one: back to unit length
                glm::vec3 d(v[0], v[1], v[2]);
                const float len = glm::length(d);
                d = len > 1e-6f ? d / len : glm::vec3(0, 0, 1);
                for (int q = 0; q < 3; ++q) putUnit(out, q, pl.bits, d[q] * 0.5f + 0.5f);
            } else {
                for (int q = 0; q < n; ++q) {
                    if (pl.srgb) out[q] = srgb8(v[q]);
                    else putUnit(out, q, pl.bits, v[q]);
                }
            }
            if (onLayer) putUnit(out, n, pl.bits, glm::mix(a, b[n] / b[n + 1], wd));
            std::vector<uint8_t>& pend = t.pendingChannel[size_t(pl.c)];
            pend.insert(pend.end(), out, out + pl.tb);
        }
        if (t.pendingTexel.empty()) t.pendingTexel.reserve(size_t(kT) * kT), t.pendingRgba.reserve(size_t(kT) * kT);
        t.pendingTexel.push_back(uint32_t(li));
        t.pendingRgba.push_back(packed);
    }, false, rects, &prepare);
    // Pass 2: write them (the tile's undo original was kept when the dab first reached it).
    size_t changed = 0;
    const bool smoothBase = planes[0].c == 0;
    for (uint32_t ti : touched_) {
        Tile* t = tilePtr_[ti].load(std::memory_order_acquire);
        if (!t) continue;
        const int x0 = int(ti % uint32_t(tilesX_)) * kTextureTile, y0 = int(ti / uint32_t(tilesX_)) * kTextureTile;
        glm::ivec2 lo{INT32_MAX}, hi{INT32_MIN};
        for (size_t q = 0; q < t->pendingTexel.size(); ++q) {
            const uint32_t li = t->pendingTexel[q];
            const int x = x0 + int(li % kTextureTile), y = y0 + int(li / kTextureTile);
            if (smoothBase) std::memcpy(&target[(size_t(y) * size_t(w) + size_t(x)) * 4], &t->pendingRgba[q], 4);
            for (const Plane& pl : planes)
                if (pl.c) std::memcpy(t->channels[size_t(pl.c)].texels + size_t(li) * size_t(pl.tb), &t->pendingChannel[size_t(pl.c)][q * size_t(pl.tb)], size_t(pl.tb));
            lo = glm::min(lo, glm::ivec2(x, y));
            hi = glm::max(hi, glm::ivec2(x + 1, y + 1));
        }
        if (t->pendingTexel.empty()) continue;
        changed += t->pendingTexel.size();
        t->pendingTexel.clear();
        t->pendingRgba.clear();
        for (auto& pend : t->pendingChannel) pend.clear();
        if (smoothBase && !tex.layers.empty() && tex.base.size() == tex.pixels.size())
            for (int y = lo.y; y < hi.y; ++y)
                for (int x = lo.x; x < hi.x; ++x) {
                    const size_t i = size_t(y) * size_t(w) + size_t(x);
                    compositeTexel(tex, i, &tex.pixels[i * 4]);
                }
        if (!tex.layers.empty())
            for (const Plane& pl : planes)
                if (pl.c) compositeChannel(tex, Channel(pl.c), lo.x, lo.y, hi.x, hi.y);
        tex.markDirty(lo.x, lo.y, hi.x, hi.y);
    }
    return changed;
}

void TexturePainter::end(UndoRecord& record) {
    if (active_) {
        auto u = std::make_unique<TextureTileUndo>();
        u->layer = layer_;
        u->texels.offsets.push_back(0);
        bool any = false;
        if (channels_ & 1u)
            for (uint32_t i = 0; i < uint32_t(tiles_.size()); ++i)
                if (tiles_[i]) {
                    u->texels.tiles.push_back(i);
                    appendTile(u->texels, tiles_[i]->original.data(), size_t(kTextureTile) * 4, kTextureTile, kTextureTile);
                    any = true;
                }
        // Material channels: one entry per (layer, channel) holding the tiles before the stroke.
        for (int c = 1; c < kChannelCount; ++c) {
            if (!(channels_ & (1u << c))) continue;
            TextureChannelTiles ct;
            ct.layer = layer_;
            ct.channel = uint8_t(c);
            for (uint32_t i = 0; i < uint32_t(tiles_.size()); ++i)
                if (tiles_[i] && tiles_[i]->channels[size_t(c)].texels) {
                    ct.tiles.push_back(i);
                    ct.old.push_back(tiles_[i]->channels[size_t(c)].original);
                }
            if (!ct.tiles.empty()) {
                u->channels.push_back(std::move(ct));
                any = true;
            }
        }
        if (any) record.textureTiles = std::move(u);
    }
    active_ = false;
    tiles_.clear();
    tilePtr_.reset();
    for (auto& plane : smoothBlur_) std::vector<std::vector<float>>().swap(plane);
    std::vector<uint32_t>().swap(tris_);
    std::vector<DabTri>().swap(dabTris_);
    bandTris_.clear();
}

size_t TextureChannelTiles::bytes() const {
    size_t n = tiles.size() * sizeof(uint32_t) + old.size() * sizeof(old[0]);
    for (const auto& t : old)
        if (t) n += sizeof(*t) + t->data.size(); // shared with nothing once the image has moved on
    return n;
}

size_t TextureTileUndo::bytes() const {
    size_t n = texels.bytes();
    for (const auto& c : channels) n += c.bytes();
    return n;
}

void TextureTileUndo::swapWith(Mesh& mesh) {
    if (!mesh.texture) return;
    PaintTexture& t = mutableTexture(mesh);
    // Material channels: swap the tile pointers with the image's (the inverse step).
    for (TextureChannelTiles& ct : channels) {
        const Channel c = Channel(ct.channel);
        if (ct.channel == 0 || ct.channel >= kChannelCount || !channelEnabled(t, c)) continue;
        if (ct.layer >= 0) syncLayerChannels(t);
        TileImage* img = ct.layer < 0 ? &t.channels[ct.channel].base
                         : ct.layer < int(t.layers.size()) ? &t.layers[size_t(ct.layer)].channels[ct.channel].image
                                                          : nullptr;
        if (!img || !img->valid()) continue;
        for (size_t i = 0; i < ct.tiles.size() && i < ct.old.size(); ++i) {
            if (ct.tiles[i] >= img->tileCount()) continue;
            TileImage::TilePtr now = img->tilePtr(ct.tiles[i]);
            img->setTilePtr(ct.tiles[i], std::move(ct.old[i]));
            ct.old[i] = std::move(now);
            const int tx = int(ct.tiles[i] % uint32_t(img->tilesX())) * kTextureTile, ty = int(ct.tiles[i] / uint32_t(img->tilesX())) * kTextureTile;
            if (!t.layers.empty()) compositeChannel(t, c, tx, ty, tx + kTextureTile, ty + kTextureTile);
            t.markDirty(tx, ty, tx + kTextureTile, ty + kTextureTile);
        }
    }
    if (texels.tiles.empty()) return;
    if (!validTexLayer(t, layer) || (layer >= 0 && t.layers.empty())) return;
    std::vector<uint8_t>& target = t.target(layer);
    if (target.size() != t.texelCount() * 4) return;
    const int tilesX = tileCount(t.width);
    PackedTexels now; // what the tiles hold now: the inverse step
    now.id = texels.id;
    now.tiles = texels.tiles;
    now.offsets.push_back(0);
    for (size_t i = 0; i < texels.tiles.size(); ++i) {
        const int tx = int(texels.tiles[i] % uint32_t(tilesX)) * kTextureTile, ty = int(texels.tiles[i] / uint32_t(tilesX)) * kTextureTile;
        const int cw = std::min(kTextureTile, t.width - tx), ch = std::min(kTextureTile, t.height - ty);
        uint8_t* at = &target[(size_t(ty) * size_t(t.width) + size_t(tx)) * 4];
        appendTile(now, at, size_t(t.width) * 4, cw, ch);
        if (cw <= 0 || ch <= 0) continue;
        writeTile(texels, i, at, size_t(t.width) * 4, cw, ch);
        if (!t.layers.empty()) compositeTexture(t, tx, ty, tx + cw, ty + ch);
        else t.markDirty(tx, ty, tx + cw, ty + ch);
    }
    texels = std::move(now);
}

void TextureStackUndo::commit(const Mesh& mesh) {
    if (committed) return;
    const std::shared_ptr<PaintTexture> whole = std::move(texture);
    texture = packTexture(whole.get(), mesh.texture.get(), planes);
    committed = true;
}

void TextureStackUndo::swapWith(Mesh& mesh) {
    commit(mesh);
    std::shared_ptr<PaintTexture> restored = texture ? unpackTexture(mesh, *texture, planes, mesh.texture.get()) : nullptr;
    std::vector<PackedTexels> inverse; // the mesh's texture now, relative to the one put back
    texture = packTexture(mesh.texture.get(), restored.get(), inverse);
    planes = std::move(inverse);
    mesh.texture = std::move(restored);
    std::swap(paintToTexture, mesh.paintToTexture);
    mesh.facesDirty = true; // the renderer keeps per-triangle UVs only while there is a texture
}

size_t TextureStackUndo::bytes() const {
    if (!texture) return 0;
    if (!committed) return texture->bytes();
    size_t n = sizeof(PaintTexture);
    for (const auto& l : texture->layers) {
        n += sizeof(TextureLayer) + l.name.size();
        for (int c = 1; c < kChannelCount; ++c) n += l.channels[size_t(c)].image.uniqueBytes();
    }
    for (int c = 1; c < kChannelCount; ++c)
        n += texture->channels[size_t(c)].base.uniqueBytes() + texture->channels[size_t(c)].composite.uniqueBytes();
    for (const auto& p : planes) n += p.bytes() + sizeof(PackedTexels);
    // (maps only this step holds, as with the images)
    if (texture->meshMaps && texture->meshMaps.use_count() == 1) n += texture->meshMaps->bytes();
    return n;
}

UndoRecord captureTexture(Mesh& mesh, std::string label) {
    UndoRecord r;
    r.label = std::move(label);
    r.texture = std::make_unique<TextureStackUndo>();
    r.texture->texture = mesh.texture;
    r.texture->paintToTexture = mesh.paintToTexture;
    if (mesh.texture) mesh.texture = cloneTexture(*mesh.texture);
    return r;
}

void finishTextureUndo(UndoRecord& record, const Mesh& mesh) {
    if (record.texture) record.texture->commit(mesh);
}

// --- Whole-texture operations ---

void bakeTexels(const Mesh& m, PaintTexture& tex, const BakeFn& fn, bool skipHidden) {
    if (m.uvs.size() != m.triangleCount() * 3 || tex.width <= 0) return;
    ensureCoverage(m, tex);
    const int w = tex.width, h = tex.height;
    std::vector<uint8_t> written((tex.texelCount() + 7) / 8, 0);
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        if (skipHidden && m.triangleHidden(t)) continue;
        const TriSetup s(m.uvs[size_t(t) * 3], m.uvs[size_t(t) * 3 + 1], m.uvs[size_t(t) * 3 + 2], w, h);
        visitTriangle(s, w, h, kTextureGutter, &tex, 0, 0, w - 1, h - 1, [&](int x, int y, const glm::vec3& b, bool) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            if (written[i >> 3] & (1u << (i & 7))) return;
            written[i >> 3] |= uint8_t(1u << (i & 7));
            fn(t, b.x, b.y, b.z, x, y);
        });
    }
}

size_t textureFill(Mesh& m, const glm::vec3& color, const std::vector<float>& vw) {
    if (!hasTexture(m) || vw.size() != m.vertexCount()) return 0;
    PaintTexture& tex = mutableTexture(m);
    const int layer = tex.layers.empty() ? -1 : tex.activeLayer;
    if (!textureLayerEditable(tex, layer)) return 0;
    std::vector<uint8_t>& target = tex.target(layer);
    const bool onLayer = layer >= 0;
    size_t changed = 0;
    bakeTexels(m, tex, [&](uint32_t t, float b0, float b1, float b2, int x, int y) {
        const glm::uvec3& tv = m.triangles[t];
        const float wgt = std::clamp(vw[tv.x] * b0 + vw[tv.y] * b1 + vw[tv.z] * b2, 0.0f, 1.0f);
        if (wgt <= 0.0f) return;
        uint8_t* px = &target[(size_t(y) * size_t(tex.width) + size_t(x)) * 4];
        uint8_t orig[4];
        std::memcpy(orig, px, 4);
        paintTexel(px, orig, onLayer, color, wgt, false);
        ++changed;
    });
    compositeTextureAll(tex);
    return changed;
}

size_t textureFill(Mesh& m, const BrushMaterial& material, bool fillColour, const std::vector<float>& vw) {
    if (!hasTexture(m) || vw.size() != m.vertexCount()) return 0;
    PaintTexture& tex = mutableTexture(m);
    const int layer = tex.layers.empty() ? -1 : tex.activeLayer;
    if (!textureLayerEditable(tex, layer)) return 0;
    std::vector<uint8_t>& target = tex.target(layer);
    const bool onLayer = layer >= 0;
    // The material channels to write: the brush's, on this texture, with an image on the target layer.
    struct Job {
        TileImage* img;
        int n;
        bool normal;
        float val[4];
    };
    std::vector<Job> jobs;
    for (int c = 1; c < kChannelCount; ++c) {
        if (!(material.channels & (1u << c)) || !channelEnabled(tex, Channel(c))) continue;
        TileImage* img = onLayer ? &tex.layers[size_t(layer)].channels[size_t(c)].image : &tex.channels[size_t(c)].base;
        if (!img->valid() || img->width() != tex.width || img->height() != tex.height) continue;
        Job j{img, channelFormat(c).components, c == int(Channel::Normal), {}};
        const std::array<float, 4> v = material.encoded(Channel(c));
        for (int k = 0; k < 4; ++k) j.val[k] = v[size_t(k)];
        jobs.push_back(j);
    }
    size_t changed = 0;
    bakeTexels(m, tex, [&](uint32_t t, float b0, float b1, float b2, int x, int y) {
        const glm::uvec3& tv = m.triangles[t];
        const float wgt = std::clamp(vw[tv.x] * b0 + vw[tv.y] * b1 + vw[tv.z] * b2, 0.0f, 1.0f);
        if (wgt <= 0.0f) return;
        if (fillColour) {
            uint8_t* px = &target[(size_t(y) * size_t(tex.width) + size_t(x)) * 4];
            uint8_t orig[4];
            std::memcpy(orig, px, 4);
            paintTexel(px, orig, onLayer, material.color, wgt, false);
        }
        for (const Job& j : jobs) { // (as paintChannelTexel: Base mixes towards the value, a layer paints over its coverage)
            float o[4] = {}, v[4] = {};
            j.img->values(x, y, o);
            if (!onLayer) {
                for (int k = 0; k < j.n; ++k) v[k] = o[k] + (j.val[k] - o[k]) * wgt;
            } else {
                const float a = o[j.n], na = a + wgt * (1.0f - a);
                for (int k = 0; k < j.n; ++k) v[k] = na > 0.0f ? (o[k] * (a * (1.0f - wgt)) + j.val[k] * wgt) / na : j.val[k];
                v[j.n] = na;
            }
            if (j.normal) {
                glm::vec3 d(v[0] * 2.0f - 1.0f, v[1] * 2.0f - 1.0f, v[2] * 2.0f - 1.0f);
                const float len = glm::length(d);
                d = len > 1e-6f ? d / len : glm::vec3(0, 0, 1);
                v[0] = d.x * 0.5f + 0.5f, v[1] = d.y * 0.5f + 0.5f, v[2] = d.z * 0.5f + 0.5f;
            }
            j.img->setValues(x, y, v);
        }
        ++changed;
    });
    if (!jobs.empty() && !tex.layers.empty()) compositeChannels(tex, 0, 0, tex.width, tex.height);
    compositeTextureAll(tex);
    return changed;
}

size_t textureFillBy(Mesh& m, const std::vector<float>& tv, const std::vector<float>& vw,
                     const std::function<glm::vec4(float)>& shade) {
    if (!hasTexture(m) || vw.size() != m.vertexCount() || tv.size() != m.vertexCount()) return 0;
    PaintTexture& tex = mutableTexture(m);
    const int layer = tex.layers.empty() ? -1 : tex.activeLayer;
    if (!textureLayerEditable(tex, layer)) return 0;
    std::vector<uint8_t>& target = tex.target(layer);
    const bool onLayer = layer >= 0;
    size_t changed = 0;
    bakeTexels(m, tex, [&](uint32_t t, float b0, float b1, float b2, int x, int y) {
        const glm::uvec3& v = m.triangles[t];
        const float wgt = std::clamp(vw[v.x] * b0 + vw[v.y] * b1 + vw[v.z] * b2, 0.0f, 1.0f);
        if (wgt <= 0.0f) return;
        const glm::vec4 c = shade(tv[v.x] * b0 + tv[v.y] * b1 + tv[v.z] * b2);
        if (c.w * wgt <= 0.0f) return;
        uint8_t* px = &target[(size_t(y) * size_t(tex.width) + size_t(x)) * 4];
        uint8_t orig[4];
        std::memcpy(orig, px, 4);
        paintTexel(px, orig, onLayer, glm::vec3(c), c.w * wgt, false);
        ++changed;
    });
    compositeTextureAll(tex);
    return changed;
}

void vertexpaintToTexture(Mesh& m) {
    if (!hasTexture(m)) return;
    PaintTexture& tex = mutableTexture(m);
    const int layer = tex.layers.empty() ? -1 : tex.activeLayer;
    std::vector<uint8_t>& target = tex.target(layer);
    bakeTexels(m, tex, [&](uint32_t t, float b0, float b1, float b2, int x, int y) {
        const glm::uvec3& tv = m.triangles[t];
        const glm::vec3 c = m.colorAt(tv.x) * b0 + m.colorAt(tv.y) * b1 + m.colorAt(tv.z) * b2;
        uint8_t* px = &target[(size_t(y) * size_t(tex.width) + size_t(x)) * 4];
        putLinear(px, c);
        px[3] = 255;
    }, false);
    compositeTextureAll(tex);
}

void textureToVertexPaint(Mesh& m) {
    if (!hasTexture(m)) return;
    const size_t nv = m.vertexCount();
    std::vector<glm::vec3> sum(nv, glm::vec3(0.0f));
    std::vector<uint32_t> count(nv, 0);
    for (size_t t = 0; t < m.triangleCount(); ++t)
        for (int c = 0; c < 3; ++c) {
            const uint32_t v = m.triangles[t][c];
            sum[v] += sampleTexture(*m.texture, m.uvs[t * 3 + size_t(c)]);
            ++count[v];
        }
    m.ensureColors();
    for (uint32_t v = 0; v < nv; ++v)
        if (count[v]) paintVertex(m, v, sum[v] / float(count[v]), 1.0f);
    m.markAllDirty();
}

Image textureImage(const PaintTexture& t) {
    Image img;
    if (t.width <= 0 || t.pixels.size() != t.texelCount() * 4) return img;
    img.width = t.width;
    img.height = t.height;
    img.rgba.resize(t.pixels.size());
    const size_t row = size_t(t.width) * 4;
    for (int y = 0; y < t.height; ++y) // bottom-up texture rows -> top-down image rows
        std::memcpy(&img.rgba[size_t(t.height - 1 - y) * row], &t.pixels[size_t(y) * row], row);
    return img;
}

namespace {
// A texture about to be filled from a file: the layers go, the material channels start again at their defaults at the
// new size, the coverage is stale.
void beginTextureLoad(PaintTexture& t, int width, int height) {
    const uint32_t channels = enabledChannelMask(t);
    t.width = width;
    t.height = height;
    t.layers.clear();
    t.base.clear();
    t.activeLayer = -1;
    for (int c = 1; c < kChannelCount; ++c) {
        t.channels[size_t(c)] = ChannelPlane();
        if (channels & (1u << c)) setChannelEnabled(t, Channel(c), true);
    }
    t.coverage.clear();
    t.coverageUvs = 0;
}
} // namespace

bool loadTextureImage(PaintTexture& t, const Image& img, std::string& error) {
    if (img.empty() || img.rgba.size() != size_t(img.width) * size_t(img.height) * 4) {
        error = "The image is empty";
        return false;
    }
    if (img.width > kMaxTextureSize || img.height > kMaxTextureSize) {
        error = "The image is larger than 16384 pixels";
        return false;
    }
    beginTextureLoad(t, img.width, img.height);
    t.pixels.resize(img.rgba.size());
    const size_t row = size_t(t.width) * 4;
    for (int y = 0; y < t.height; ++y) std::memcpy(&t.pixels[size_t(y) * row], &img.rgba[size_t(t.height - 1 - y) * row], row);
    for (size_t i = 3; i < t.pixels.size(); i += 4) t.pixels[i] = 255; // the paint is opaque
    t.markAllDirty();
    return true;
}

bool loadTextureFile(PaintTexture& t, const std::string& path, std::string& error, const BigProgress& progress) {
    std::string probeError;
    BigImageLimits limits;
    limits.maxSide = kMaxTextureSize;
    auto reader = openBigImage(path, probeError, limits);
    if (!reader) {
        if (probeError.find("too large") != std::string::npos) {
            error = "The image is larger than 16384 pixels";
            return false;
        }
        Image img; // not a PNG: the general loader (JPEG, TGA, ... are small; stb refuses a huge one)
        if (!Image::load(path, img, error)) return false;
        return loadTextureImage(t, img, error);
    }
    const int side = std::max(reader->width(), reader->height());
    if (side > 8192)
        if (const std::string why = textureSizeProblem(kLargeTextureSize, 0); !why.empty()) {
            error = why;
            return false;
        }
    beginTextureLoad(t, reader->width(), reader->height());
    try {
        t.pixels.assign(t.texelCount() * 4, 255);
    } catch (const std::bad_alloc&) {
        error = "Not enough memory for a " + std::to_string(t.width) + " x " + std::to_string(t.height) + " texture";
        return false;
    }
    const size_t row = size_t(t.width) * 4;
    while (!reader->done()) {
        const int y = reader->rowsRead();
        uint8_t* dst = &t.pixels[size_t(t.height - 1 - y) * row];
        if (!reader->readRow(dst, BigFormat::U8, 4, error)) return false;
        for (size_t i = 3; i < row; i += 4) dst[i] = 255; // the paint is opaque
        if (progress && (y & 63) == 0 && !progress(float(y) / float(t.height))) {
            error = "Cancelled";
            return false;
        }
    }
    t.markAllDirty();
    return true;
}

bool saveTexturePng(const PaintTexture& t, const std::string& path, std::string& error, const BigProgress& progress) {
    if (t.width <= 0 || t.pixels.size() != t.texelCount() * 4) {
        error = "The texture is empty";
        return false;
    }
    BigPngWriter w;
    if (!w.open(path, t.width, t.height, 4, 8, error)) return false;
    const size_t row = size_t(t.width) * 4;
    for (int y = 0; y < t.height; ++y) { // bottom-up texture rows -> top-down image rows
        if (!w.writeRow(&t.pixels[size_t(t.height - 1 - y) * row], error)) return false;
        if (progress && (y & 63) == 0 && !progress(float(y) / float(t.height))) {
            w.abort();
            error = "Cancelled";
            return false;
        }
    }
    return w.finish(error);
}

bool encodeTexturePng(int width, int height, const std::vector<uint8_t>& rgba, std::vector<uint8_t>& png, std::string& error) {
    if (rgba.size() != size_t(width) * size_t(height) * 4) {
        error = "The texture data has the wrong size";
        return false;
    }
    BigPngWriter w;
    if (!w.openMemory(png, width, height, 4, 8, error)) return false;
    const size_t row = size_t(width) * 4;
    for (int y = 0; y < height; ++y)
        if (!w.writeRow(&rgba[size_t(height - 1 - y) * row], error)) return false;
    return w.finish(error);
}

bool decodeTexturePng(const uint8_t* png, size_t size, int width, int height, std::vector<uint8_t>& rgba, std::string& error) {
    BigImageLimits limits;
    limits.maxSide = kMaxTextureSize;
    auto r = openBigImageMemory(png, size, error, limits);
    if (!r) return false;
    if (r->width() != width || r->height() != height) {
        error = "The image is " + std::to_string(r->width()) + "x" + std::to_string(r->height());
        return false;
    }
    try {
        rgba.resize(size_t(width) * size_t(height) * 4);
    } catch (const std::bad_alloc&) {
        error = "Not enough memory for the texture";
        return false;
    }
    const size_t row = size_t(width) * 4;
    while (!r->done()) {
        const int y = r->rowsRead();
        if (!r->readRow(&rgba[size_t(height - 1 - y) * row], BigFormat::U8, 4, error)) return false;
    }
    return true;
}

// --- Layer stack ---

bool textureLayerEditable(const PaintTexture& t, int layer) {
    if (layer == -1) return true;
    if (!validTexLayer(t, layer)) return false;
    const TextureLayer& l = t.layers[size_t(layer)];
    return !l.locked && l.visible;
}

std::string uniqueTextureLayerName(const PaintTexture& t, const std::string& wanted) {
    const std::string stem = wanted.empty() ? "Layer" : wanted;
    auto used = [&](const std::string& n) { return findTextureLayer(t, n) != -2; };
    if (!wanted.empty() && !used(stem)) return stem;
    for (int i = 2;; ++i) {
        std::string n = stem + " " + std::to_string(i);
        if (!used(n)) return n;
    }
}

int findTextureLayer(const PaintTexture& t, const std::string& name) {
    for (size_t i = 0; i < t.layers.size(); ++i)
        if (t.layers[i].name == name) return int(i);
    return name == "Base" ? -1 : -2;
}

int addTextureLayer(PaintTexture& t, std::string name, int above) {
    ensureStack(t);
    TextureLayer l;
    l.name = uniqueTextureLayerName(t, name.empty() ? "Layer " + std::to_string(t.layers.size() + 1) : name);
    l.rgba.resize(t.texelCount() * 4);
    for (size_t i = 0; i < l.rgba.size(); i += 4) l.rgba[i] = l.rgba[i + 1] = l.rgba[i + 2] = 255, l.rgba[i + 3] = 0;
    if (above == -2) above = int(t.layers.size()) - 1;
    above = std::clamp(above, -1, int(t.layers.size()) - 1);
    t.layers.insert(t.layers.begin() + (above + 1), std::move(l));
    t.activeLayer = above + 1;
    syncLayerChannels(t); // transparent material channels (null tiles: no texel memory)
    compositeChannels(t, 0, 0, t.width, t.height);
    return above + 1;
}

int duplicateTextureLayer(PaintTexture& t, int layer) {
    if (!validTexLayer(t, layer)) return -2;
    ensureStack(t);
    TextureLayer copy;
    if (layer < 0) {
        copy.name = "Base";
        copy.rgba = t.base;
        for (size_t i = 3; i < copy.rgba.size(); i += 4) copy.rgba[i] = 255;
        for (int c = 1; c < kChannelCount; ++c)
            if (channelEnabled(t, Channel(c))) copy.channels[size_t(c)].image = layerImageFromBase(t.channels[size_t(c)].base);
    } else {
        copy = t.layers[size_t(layer)];
        copy.id = newTextureLayerId();
        copy.locked = false;
    }
    copy.name = uniqueTextureLayerName(t, copy.name + " copy");
    t.layers.insert(t.layers.begin() + (layer + 1), std::move(copy));
    syncLayerChannels(t);
    t.activeLayer = layer + 1;
    compositeTextureAll(t);
    return layer + 1;
}

bool removeTextureLayer(PaintTexture& t, int layer) {
    if (layer < 0 || layer >= int(t.layers.size())) return false;
    t.layers.erase(t.layers.begin() + layer);
    t.activeLayer = std::max(std::min(layer, int(t.layers.size()) - 1), -1);
    compositeTextureAll(t);
    dropStackIfEmpty(t);
    return true;
}

bool moveTextureLayer(PaintTexture& t, int layer, int direction) {
    const int to = layer + (direction > 0 ? 1 : -1);
    if (layer < 0 || layer >= int(t.layers.size()) || to < 0 || to >= int(t.layers.size())) return false;
    std::swap(t.layers[size_t(layer)], t.layers[size_t(to)]);
    if (t.activeLayer == layer) t.activeLayer = to;
    else if (t.activeLayer == to) t.activeLayer = layer;
    compositeTextureAll(t);
    return true;
}

bool mergeTextureLayerDown(PaintTexture& t, int layer, std::string& error) {
    if (layer < 0 || layer >= int(t.layers.size())) {
        error = "Choose a layer above Base to merge down";
        return false;
    }
    TextureLayer& up = t.layers[size_t(layer)];
    if (up.locked) {
        error = "Layer '" + up.name + "' is locked";
        return false;
    }
    const size_t n = t.texelCount();
    // Material channels first (the colour merge below changes `low`'s opacity).
    for (int c = 1; c < kChannelCount; ++c) {
        if (!channelEnabled(t, Channel(c))) continue;
        const LayerChannel& uc = up.channels[size_t(c)];
        if (!up.visible || !uc.enabled || !uc.image.valid()) continue;
        const bool normal = c == int(Channel::Normal);
        if (layer == 0) {
            mergeChannelIntoBase(t.channels[size_t(c)].base, uc.image, up.opacity * uc.opacity, uc.blend, normal);
        } else {
            TextureLayer& low = t.layers[size_t(layer - 1)];
            if (low.locked || !low.visible) break; // refused below
            LayerChannel& lc = low.channels[size_t(c)];
            if (!lc.image.valid()) continue;
            mergeChannelIntoLayer(lc.image, low.opacity * lc.opacity, uc.image, up.opacity * uc.opacity, uc.blend, normal);
            lc.opacity = 1.0f;
        }
    }
    if (layer == 0) {
        if (up.visible)
            parallelRows(t.height, n, [&](int b, int e) {
                for (size_t i = size_t(b) * size_t(t.width); i < size_t(e) * size_t(t.width); ++i) {
                    const uint8_t* s = &up.rgba[i * 4];
                    const float a = std::min(float(s[3]) / 255.0f * up.opacity, 1.0f);
                    if (a <= 0.0f) continue;
                    uint8_t* d = &t.base[i * 4];
                    const glm::vec3 c = glm::vec3(d[0], d[1], d[2]) / 255.0f, src = glm::vec3(s[0], s[1], s[2]) / 255.0f;
                    const glm::vec3 o = glm::mix(c, glm::clamp(blendColors(up.blend, c, src), 0.0f, 1.0f), a);
                    d[0] = unit8(o.x), d[1] = unit8(o.y), d[2] = unit8(o.z);
                }
            });
    } else {
        TextureLayer& low = t.layers[size_t(layer - 1)];
        if (low.locked) {
            error = "Layer '" + low.name + "' is locked";
            return false;
        }
        if (!low.visible) {
            error = "Show layer '" + low.name + "' before merging into it";
            return false;
        }
        parallelRows(t.height, n, [&](int b, int e) {
            for (size_t i = size_t(b) * size_t(t.width); i < size_t(e) * size_t(t.width); ++i) {
                uint8_t* d = &low.rgba[i * 4];
                const uint8_t* s = &up.rgba[i * 4];
                const float ab = std::min(float(d[3]) / 255.0f * low.opacity, 1.0f);
                const float as = up.visible ? std::min(float(s[3]) / 255.0f * up.opacity, 1.0f) : 0.0f;
                if (as <= 0.0f) {
                    d[3] = unit8(ab);
                    continue;
                }
                const glm::vec3 cb = glm::vec3(d[0], d[1], d[2]) / 255.0f, cs = glm::vec3(s[0], s[1], s[2]) / 255.0f;
                const glm::vec3 mixed = glm::clamp(blendColors(up.blend, cb, cs), 0.0f, 1.0f);
                const float ao = as + ab * (1.0f - as);
                const glm::vec3 co = (as * (1.0f - ab) * cs + as * ab * mixed + (1.0f - as) * ab * cb) / ao;
                d[0] = unit8(co.x), d[1] = unit8(co.y), d[2] = unit8(co.z), d[3] = unit8(ao);
            }
        });
        low.opacity = 1.0f;
    }
    if (layer > 0 && t.layers[size_t(layer - 1)].fill) t.layers[size_t(layer - 1)].fillEdited = true;
    t.layers.erase(t.layers.begin() + layer);
    t.activeLayer = layer - 1;
    compositeTextureAll(t);
    dropStackIfEmpty(t);
    return true;
}

void flattenTextureLayers(PaintTexture& t) {
    if (t.layers.empty()) return;
    compositeTextureAll(t);
    for (int c = 1; c < kChannelCount; ++c)
        if (channelEnabled(t, Channel(c))) t.channels[size_t(c)].base = channelImage(t, Channel(c));
    t.layers.clear();
    t.base = t.pixels;
    dropStackIfEmpty(t);
}

void clearTextureLayer(PaintTexture& t, int layer) {
    // Material channels go back to their default (Base) or to transparent (a layer) too.
    for (int c = 1; c < kChannelCount; ++c) {
        if (!channelEnabled(t, Channel(c))) continue;
        TileImage* img = layer < 0 ? &t.channels[size_t(c)].base
                         : layer < int(t.layers.size()) ? &t.layers[size_t(layer)].channels[size_t(c)].image
                                                        : nullptr;
        if (img && img->valid()) img->reset(img->width(), img->height(), img->components(), img->bits(), img->fill());
    }
    if (t.layers.empty()) {
        std::fill(t.pixels.begin(), t.pixels.end(), uint8_t(255));
        t.markAllDirty();
        return;
    }
    if (layer < 0) std::fill(t.base.begin(), t.base.end(), uint8_t(255));
    else if (layer < int(t.layers.size())) {
        if (t.layers[size_t(layer)].fill) t.layers[size_t(layer)].fillEdited = true;
        std::vector<uint8_t>& px = t.layers[size_t(layer)].rgba;
        for (size_t i = 0; i < px.size(); i += 4) px[i] = px[i + 1] = px[i + 2] = 255, px[i + 3] = 0;
    }
    compositeTextureAll(t);
}

uint64_t meshUvFingerprint(const Mesh& mesh) { return uvFingerprint(mesh); }

bool texelTile(const Mesh& m, int width, int height, uint32_t tile, TexelTile& out) {
    if (m.uvs.size() != m.triangleCount() * 3 || width <= 0 || height <= 0) return false;
    const uint64_t key = paintKey(m, width, height);
    const PaintCacheEntry e = paintCache(m, width, height, key);
    if (tile >= uint32_t(e.index->tilesX) * uint32_t(e.index->tilesY)) return false;
    PaintTexture dims; // (buildTexelMap reads the size only)
    dims.width = width;
    dims.height = height;
    const std::unique_ptr<TexelMapTile> map = buildTexelMap(m, dims, *e.index, tile);
    constexpr size_t n = size_t(kTextureTile) * kTextureTile;
    out.tri.assign(map->tri.begin(), map->tri.end());
    out.bary.resize(n);
    for (size_t i = 0; i < n; ++i) out.bary[i] = glm::vec2(map->bary[i * 2], map->bary[i * 2 + 1]) / 65535.0f;
    return true;
}

bool triangleTiles(const Mesh& m, int width, int height, uint32_t tri, int& tx0, int& ty0, int& tx1, int& ty1) {
    if (m.uvs.size() != m.triangleCount() * 3 || tri >= m.triangleCount()) return false;
    const PaintCacheEntry e = paintCache(m, width, height, paintKey(m, width, height));
    const uint8_t* o = &e.index->triTiles[size_t(tri) * 4];
    if (o[0] > o[2]) return false;
    tx0 = o[0], ty0 = o[1], tx1 = o[2], ty1 = o[3];
    return true;
}

} // namespace sf
