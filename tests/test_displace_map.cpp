// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Apply Displacement Map (core/DisplaceMap.h, Tool > Reshape): what it promises, measured. Height = (texel - midlevel) x
// strength along the normal; bilinear sampling at the texel centres with v = 0 at the bottom; a vertex on a UV seam gets the
// average of its corners' samples whatever the triangle order; UDIM tiles each read their own map; the mask holds and hidden
// faces stay; a mesh too coarse for the map is warned about, not refused; one undo step; 8/16-bit PNG, float EXR and TIFF
// (every layout the reader takes: strips and tiles, none / LZW / Deflate / PackBits, both predictors, both byte orders,
// BigTIFF) give the same heights; a map that does not fit memory is refused with its size. SF_BIG_MAPS=1 adds the 16K map
// under the 4 GB bar (heavy.sh / the PC only).
#include "TestHarness.h"

#include "core/BakeImage.h"
#include "core/BigImage.h"
#include "core/BigImageFormats.h"
#include "core/Benchmark.h"
#include "core/BrushAlpha.h"
#include "core/Commands.h"
#include "core/DisplaceMap.h"
#include "core/MemoryGuard.h"
#include "core/Primitives.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>

using namespace sf;
using glm::vec2;
using glm::vec3;

namespace {

// A grid of float texels (row 0 = top), any size: the small interface the sampling is tested against.
class GridMap final : public DisplaceSource {
public:
    GridMap(int w, int h, std::function<float(int, int)> f) : w_(w), h_(h), v_(size_t(w) * size_t(h)) {
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) v_[size_t(y) * size_t(w) + size_t(x)] = f(x, y);
    }
    int width() const override { return w_; }
    int height() const override { return h_; }
    float texel(int x, int y) const override { return v_[size_t(y) * size_t(w_) + size_t(x)]; }

private:
    int w_, h_;
    std::vector<float> v_;
};

DisplaceLoader constantMap(float value) {
    return [value](int, std::string&) { return std::make_shared<GridMap>(4, 4, [value](int, int) { return value; }); };
}

// A plane (makePlane) with UVs from its two long axes: u, v over 0..uSpan across it. Normals point along its third axis.
Mesh planeWithUvs(int resolution, float uSpan = 1.0f) {
    Mesh m = makePlane(resolution, 2.0f);
    const AABB b = m.bounds();
    const vec3 e = b.extent();
    int a0 = 0, a1 = 1;
    if (e.x < 1e-4f) a0 = 1, a1 = 2;
    else if (e.y < 1e-4f) a0 = 0, a1 = 2;
    m.uvs.resize(m.triangles.size() * 3);
    for (size_t t = 0; t < m.triangles.size(); ++t)
        for (int k = 0; k < 3; ++k) {
            const vec3 p = m.positions[m.triangles[t][k]];
            m.uvs[t * 3 + size_t(k)] = vec2((p[a0] - b.min[a0]) / e[a0] * uSpan, (p[a1] - b.min[a1]) / e[a1]);
        }
    m.recomputeAllNormals();
    return m;
}

float along(const Mesh& m, const std::vector<vec3>& P, size_t i) { return glm::dot(P[i] - m.positions[i], m.normals[i]); }

bool displace(const Mesh& m, const DisplaceSettings& s, const DisplaceLoader& load, DisplaceResult& r) {
    std::string error;
    const bool ok = displaceMapPositions(m, s, load, r, error);
    if (!ok) std::printf("  displace failed: %s\n", error.c_str());
    return ok;
}

// ---- A small TIFF writer: every layout the reader takes ----

struct TiffOpts {
    bool be = false, big = false, flt = false;
    int bits = 16, spp = 1, comp = 1, pred = 1, tile = 0, rowsPerStrip = 7, photometric = 1;
};

void put(std::vector<uint8_t>& o, uint64_t v, int n, bool be) {
    for (int i = 0; i < n; ++i) o.push_back(uint8_t(v >> (8 * (be ? n - 1 - i : i))));
}

std::vector<uint8_t> lzwEncode(const std::vector<uint8_t>& in) {
    std::vector<uint8_t> out;
    uint32_t buf = 0;
    int have = 0, bits = 9;
    auto emit = [&](int code) {
        buf = (buf << bits) | uint32_t(code);
        have += bits;
        while (have >= 8) out.push_back(uint8_t(buf >> (have - 8))), have -= 8;
        buf &= (1u << have) - 1;
    };
    std::map<uint32_t, int> table;
    int next = 258, w = -1;
    emit(256);
    for (uint8_t c : in) {
        if (w < 0) { w = c; continue; }
        const uint32_t key = (uint32_t(w) << 8) | c;
        const auto it = table.find(key);
        if (it != table.end()) { w = it->second; continue; }
        emit(w);
        table[key] = next++;
        if (next > (1 << bits) - 1 && bits < 12) ++bits;
        if (next >= 4093) { emit(256); table.clear(); next = 258; bits = 9; }
        w = c;
    }
    if (w >= 0) emit(w);
    emit(257);
    if (have) out.push_back(uint8_t(buf << (8 - have)));
    return out;
}

std::vector<uint8_t> packBitsEncode(const std::vector<uint8_t>& in) { // (literal runs only, plus runs of equal bytes)
    std::vector<uint8_t> out;
    size_t i = 0;
    while (i < in.size()) {
        size_t run = 1;
        while (i + run < in.size() && in[i + run] == in[i] && run < 128) ++run;
        if (run >= 3) { out.push_back(uint8_t(int8_t(1 - int(run)))); out.push_back(in[i]); i += run; continue; }
        size_t lit = 0;
        while (i + lit < in.size() && lit < 128 && !(i + lit + 2 < in.size() && in[i + lit] == in[i + lit + 1] && in[i + lit] == in[i + lit + 2])) ++lit;
        if (lit == 0) lit = 1;
        out.push_back(uint8_t(lit - 1));
        out.insert(out.end(), in.begin() + long(i), in.begin() + long(i + lit));
        i += lit;
    }
    return out;
}

std::vector<uint8_t> zlibStored(const std::vector<uint8_t>& in) { // (Deflate stored blocks: the reader's inflate path)
    std::vector<uint8_t> out = {0x78, 0x01};
    size_t i = 0;
    do {
        const size_t n = std::min<size_t>(in.size() - i, 65535);
        out.push_back(i + n >= in.size() ? 1 : 0);
        out.push_back(uint8_t(n)), out.push_back(uint8_t(n >> 8));
        out.push_back(uint8_t(~n)), out.push_back(uint8_t((~n) >> 8));
        out.insert(out.end(), in.begin() + long(i), in.begin() + long(i + n));
        i += n;
    } while (i < in.size());
    uint32_t a = 1, b = 0;
    for (uint8_t c : in) a = (a + c) % 65521, b = (b + a) % 65521;
    const uint32_t ad = (b << 16) | a;
    for (int s = 24; s >= 0; s -= 8) out.push_back(uint8_t(ad >> s));
    return out;
}

// `values`: w x h x spp samples, 0..1 (or the stored value for float). Returns the file's bytes.
std::vector<uint8_t> makeTiff(int w, int h, const std::vector<float>& values, const TiffOpts& o) {
    const int bytes = o.bits / 8;
    const bool predFloat = o.pred == 3;
    auto sampleBytes = [&](float v, uint8_t* dst) { // native little-endian
        if (o.flt) {
            if (o.bits == 32) std::memcpy(dst, &v, 4);
        } else if (o.bits == 8) dst[0] = uint8_t(std::lround(v * 255.0f));
        else if (o.bits == 16) { const uint16_t q = uint16_t(std::lround(v * 65535.0f)); std::memcpy(dst, &q, 2); }
        else { const uint32_t q = uint32_t(std::llround(double(v) * 4294967295.0)); std::memcpy(dst, &q, 4); }
    };
    const int cw = o.tile ? o.tile : w, ch = o.tile ? o.tile : o.rowsPerStrip;
    const int across = (w + cw - 1) / cw, down = (h + ch - 1) / ch;
    std::vector<std::vector<uint8_t>> chunks;
    for (int cy = 0; cy < down; ++cy)
        for (int cx = 0; cx < (o.tile ? across : 1); ++cx) {
            const int rows = o.tile ? ch : std::min(ch, h - cy * ch), cols = o.tile ? cw : w;
            std::vector<uint8_t> raw(size_t(rows) * size_t(cols) * size_t(o.spp) * size_t(bytes), 0);
            for (int r = 0; r < rows; ++r)
                for (int x = 0; x < cols; ++x) {
                    const int X = (o.tile ? cx * cw : 0) + x, Y = cy * ch + r;
                    if (X >= w || Y >= h) continue;
                    for (int s = 0; s < o.spp; ++s)
                        sampleBytes(values[(size_t(Y) * size_t(w) + size_t(X)) * size_t(o.spp) + size_t(s)],
                                    &raw[((size_t(r) * size_t(cols) + size_t(x)) * size_t(o.spp) + size_t(s)) * size_t(bytes)]);
                }
            const size_t rb = size_t(cols) * size_t(o.spp) * size_t(bytes);
            if (o.pred == 2) {
                for (int r = 0; r < rows; ++r)
                    for (int x = cols - 1; x >= 1; --x)
                        for (int s = 0; s < o.spp; ++s) {
                            uint8_t* p = &raw[size_t(r) * rb + (size_t(x) * size_t(o.spp) + size_t(s)) * size_t(bytes)];
                            const uint8_t* q = p - size_t(o.spp) * size_t(bytes);
                            if (bytes == 1) *p = uint8_t(*p - *q);
                            else if (bytes == 2) { uint16_t a, b; std::memcpy(&a, p, 2); std::memcpy(&b, q, 2); a = uint16_t(a - b); std::memcpy(p, &a, 2); }
                            else { uint32_t a, b; std::memcpy(&a, p, 4); std::memcpy(&b, q, 4); a -= b; std::memcpy(p, &a, 4); }
                        }
            } else if (predFloat) {
                const size_t wc = size_t(cols) * size_t(o.spp);
                std::vector<uint8_t> tmp(rb);
                for (int r = 0; r < rows; ++r) {
                    uint8_t* row = &raw[size_t(r) * rb];
                    for (size_t k = 0; k < wc; ++k)
                        for (int b = 0; b < bytes; ++b) tmp[size_t(b) * wc + k] = row[k * size_t(bytes) + size_t(bytes - b - 1)];
                    for (size_t cc = rb - 1; cc > size_t(o.spp) - 1; --cc) tmp[cc] = uint8_t(tmp[cc] - tmp[cc - size_t(o.spp)]);
                    std::memcpy(row, tmp.data(), rb);
                }
            }
            if (o.be && !predFloat && bytes > 1)
                for (size_t i = 0; i + size_t(bytes) <= raw.size(); i += size_t(bytes)) std::reverse(raw.begin() + long(i), raw.begin() + long(i) + bytes);
            chunks.push_back(o.comp == 5 ? lzwEncode(raw) : o.comp == 32773 ? packBitsEncode(raw) : (o.comp == 8 ? zlibStored(raw) : raw));
        }
    std::vector<uint8_t> f;
    const int osz = o.big ? 8 : 4;
    f.push_back(o.be ? 'M' : 'I'), f.push_back(o.be ? 'M' : 'I');
    put(f, o.big ? 43 : 42, 2, o.be);
    if (o.big) put(f, 8, 2, o.be), put(f, 0, 2, o.be), put(f, 0, 8, o.be); // (first IFD offset patched below)
    else put(f, 0, 4, o.be);
    std::vector<uint64_t> offsets, counts;
    for (const auto& c : chunks) {
        offsets.push_back(f.size());
        counts.push_back(c.size());
        f.insert(f.end(), c.begin(), c.end());
        if (f.size() % 2) f.push_back(0);
    }
    struct Tag { uint16_t tag, type; std::vector<uint64_t> v; };
    std::vector<Tag> tags = {{256, 4, {uint64_t(w)}}, {257, 4, {uint64_t(h)}},
                             {258, 3, std::vector<uint64_t>(size_t(o.spp), uint64_t(o.bits))}, {259, 3, {uint64_t(o.comp)}},
                             {262, 3, {uint64_t(o.photometric)}}, {277, 3, {uint64_t(o.spp)}}, {284, 3, {1}}};
    if (o.pred != 1) tags.push_back({317, 3, {uint64_t(o.pred)}});
    if (o.flt) tags.push_back({339, 3, std::vector<uint64_t>(size_t(o.spp), 3)});
    if (o.tile) {
        tags.push_back({322, 3, {uint64_t(o.tile)}}), tags.push_back({323, 3, {uint64_t(o.tile)}});
        tags.push_back({324, o.big ? uint16_t(16) : uint16_t(4), offsets}), tags.push_back({325, 4, counts});
    } else {
        tags.push_back({273, o.big ? uint16_t(16) : uint16_t(4), offsets}), tags.push_back({278, 4, {uint64_t(o.rowsPerStrip)}});
        tags.push_back({279, 4, counts});
    }
    std::sort(tags.begin(), tags.end(), [](const Tag& a, const Tag& b) { return a.tag < b.tag; });
    auto tsize = [](int type) { return type == 3 ? 2 : type == 16 ? 8 : 4; };
    std::vector<uint64_t> where(tags.size(), 0); // out-of-line values' offsets (0: inline)
    for (size_t i = 0; i < tags.size(); ++i)
        if (tags[i].v.size() * size_t(tsize(tags[i].type)) > size_t(osz)) {
            if (f.size() % 2) f.push_back(0);
            where[i] = f.size();
            for (uint64_t v : tags[i].v) put(f, v, tsize(tags[i].type), o.be);
        }
    if (f.size() % 2) f.push_back(0);
    const uint64_t ifd = f.size();
    put(f, tags.size(), o.big ? 8 : 2, o.be);
    for (size_t i = 0; i < tags.size(); ++i) {
        put(f, tags[i].tag, 2, o.be), put(f, tags[i].type, 2, o.be);
        put(f, tags[i].v.size(), o.big ? 8 : 4, o.be);
        if (where[i]) put(f, where[i], osz, o.be);
        else {
            for (uint64_t v : tags[i].v) put(f, v, tsize(tags[i].type), o.be);
            for (size_t k = tags[i].v.size() * size_t(tsize(tags[i].type)); k < size_t(osz); ++k) f.push_back(0);
        }
    }
    put(f, 0, osz, o.be); // (no next directory)
    // The first directory's offset.
    for (int i = 0; i < osz; ++i) f[size_t((o.big ? 8 : 4) + i)] = uint8_t(ifd >> (8 * (o.be ? osz - 1 - i : i)));
    return f;
}

} // namespace

// ---- Sampling ----

TEST(displace_sample_is_bilinear_at_texel_centres_and_v_points_up) {
    const GridMap g(4, 4, [](int x, int y) { return float(x) * 0.1f + float(y) * 0.01f; });
    // Texel centres return the texel; v = 1 is row 0 (the top).
    CHECK(std::abs(displaceSample(g, 0.125f, 1.0f - 0.125f, false) - g.texel(0, 0)) < 1e-6f);
    CHECK(std::abs(displaceSample(g, 0.875f, 0.125f, false) - g.texel(3, 3)) < 1e-6f);
    CHECK(std::abs(displaceSample(g, 0.375f, 0.625f, false) - g.texel(1, 1)) < 1e-6f);
    // Halfway between four centres: their mean.
    const float mean = (g.texel(1, 1) + g.texel(2, 1) + g.texel(1, 2) + g.texel(2, 2)) * 0.25f;
    CHECK(std::abs(displaceSample(g, 0.5f, 0.5f, false) - mean) < 1e-6f);
    // The edges hold; a plain map repeats past 0..1, a tile's edge holds.
    CHECK(std::abs(displaceSample(g, 0.0f, 0.5f, false) - displaceSample(g, 0.125f, 0.5f, false)) < 1e-6f);
    CHECK(std::abs(displaceSample(g, 1.375f, 0.625f, true) - displaceSample(g, 0.375f, 0.625f, true)) < 1e-6f);
    CHECK(std::abs(displaceSample(g, 1.375f, 0.625f, false) - g.texel(3, 1)) < 1e-6f);
    // Top-bright map: bright at v = 1, dark at v = 0.
    const GridMap top(4, 4, [](int, int y) { return y == 0 ? 1.0f : 0.0f; });
    CHECK(displaceSample(top, 0.5f, 1.0f, false) > 0.99f && displaceSample(top, 0.5f, 0.0f, false) < 0.01f);
}

TEST(displace_height_is_texel_minus_midlevel_times_strength_along_normals) {
    const Mesh m = planeWithUvs(10);
    DisplaceSettings s;
    s.strength = 2.0f;
    DisplaceResult r;
    CHECK(displace(m, s, constantMap(0.5f), r));
    CHECK(r.positions == m.positions && r.moved == 0); // midlevel: no change
    CHECK(displace(m, s, constantMap(1.0f), r));
    for (size_t i = 0; i < m.positions.size(); ++i) {
        CHECK(std::abs(along(m, r.positions, i) - 1.0f) < 1e-5f);
        CHECK(glm::length(r.positions[i] - m.positions[i] - m.normals[i] * 1.0f) < 1e-5f); // (only along the normal)
    }
    s.midlevel = 0.0f; // a 0..1 map that only rises
    CHECK(displace(m, s, constantMap(0.5f), r));
    CHECK(std::abs(along(m, r.positions, 3) - 1.0f) < 1e-5f);
    s.strength = -2.0f; // inside out
    CHECK(displace(m, s, constantMap(0.5f), r));
    CHECK(std::abs(along(m, r.positions, 3) + 1.0f) < 1e-5f);
}

TEST(displace_seam_vertex_takes_the_mean_of_its_corners_in_any_triangle_order) {
    Mesh m = planeWithUvs(8);
    // A seam: the corners of one vertex that lie in its second-and-later triangles sit in a shifted island.
    uint32_t seam = 0;
    std::vector<size_t> corners;
    for (uint32_t v = 0; v < m.positions.size() && corners.size() < 3; ++v) {
        corners.clear();
        for (size_t t = 0; t < m.triangles.size(); ++t)
            for (int k = 0; k < 3; ++k)
                if (m.triangles[t][k] == v) corners.push_back(t * 3 + size_t(k));
        seam = v;
    }
    CHECK(corners.size() >= 3);
    for (size_t i = 1; i < corners.size(); ++i) m.uvs[corners[i]].x += 0.25f;
    const GridMap ramp(64, 4, [](int x, int) { return float(x) / 63.0f; });
    DisplaceSettings s;
    s.strength = 1.0f;
    const DisplaceLoader load = [&](int, std::string&) { return std::make_shared<GridMap>(ramp); };
    DisplaceResult a;
    CHECK(displace(m, s, load, a));
    float sum = 0.0f;
    for (size_t c : corners) sum += displaceSample(ramp, m.uvs[c].x, m.uvs[c].y, true);
    const float expect = (sum / float(corners.size()) - 0.5f) * s.strength;
    CHECK(std::abs(along(m, a.positions, seam) - expect) < 1e-5f);
    // The same with the triangles in the other order.
    Mesh rev = m;
    const size_t nt = m.triangles.size();
    for (size_t t = 0; t < nt; ++t) {
        rev.triangles[t] = m.triangles[nt - 1 - t];
        for (int k = 0; k < 3; ++k) rev.uvs[t * 3 + size_t(k)] = m.uvs[(nt - 1 - t) * 3 + size_t(k)];
    }
    DisplaceResult b;
    CHECK(displace(rev, s, load, b));
    for (size_t i = 0; i < a.positions.size(); ++i) CHECK(glm::distance(a.positions[i], b.positions[i]) < 1e-5f);
}

TEST(displace_udim_tiles_each_read_their_own_map) {
    const Mesh m = planeWithUvs(20, 2.0f);
    CHECK((displaceTiles(m, true) == std::vector<int>{1001, 1002}));
    CHECK((displaceTiles(m, false) == std::vector<int>{1001}));
    std::vector<int> asked;
    const DisplaceLoader load = [&](int tile, std::string&) {
        asked.push_back(tile);
        return std::make_shared<GridMap>(8, 8, [tile](int, int) { return tile == 1001 ? 0.75f : 0.25f; });
    };
    DisplaceSettings s;
    s.strength = 4.0f;
    s.udim = true;
    DisplaceResult r;
    CHECK(displace(m, s, load, r));
    CHECK((asked == std::vector<int>{1001, 1002}) && r.tilesUsed == 2);
    size_t lo = 0, hi = 0;
    for (size_t t = 0; t < m.triangles.size(); ++t)
        for (int k = 0; k < 3; ++k) {
            const uint32_t v = m.triangles[t][k];
            const float u = m.uvs[t * 3 + size_t(k)].x;
            if (u < 0.9f) {
                CHECK(std::abs(along(m, r.positions, v) - 1.0f) < 1e-5f);
                ++hi;
            }
            if (u > 1.1f) {
                CHECK(std::abs(along(m, r.positions, v) + 1.0f) < 1e-5f);
                ++lo;
            }
        }
    CHECK(lo > 0 && hi > 0);
    // A tile whose map can't be read stays flat and is said so; no readable tile at all is an error.
    const DisplaceLoader one = [&](int tile, std::string& err) -> std::shared_ptr<const DisplaceSource> {
        if (tile == 1002) return err = "no such file", nullptr;
        return std::make_shared<GridMap>(8, 8, [](int, int) { return 1.0f; });
    };
    CHECK(displace(m, s, one, r));
    CHECK(r.tilesMissing == 1 && r.warning.find("1 UDIM tile") != std::string::npos);
    std::string error;
    CHECK(!displaceMapPositions(m, s, [](int, std::string& e) -> std::shared_ptr<const DisplaceSource> { return e = "gone", nullptr; }, r, error));
    CHECK(error == "gone");
    // Tile file names.
    CHECK(displaceTilePath("/maps/rock.<UDIM>.exr", 1012) == "/maps/rock.1012.exr");
    CHECK(displaceTilePath("/maps/rock.1001.exr", 1003) == "/maps/rock.1003.exr");
    CHECK(displaceTilePath("/maps/rock_1001.png", 1011) == "/maps/rock_1011.png");
    CHECK(displaceTilePath("/m2000/rock.png", 1002).empty() && !displacePathHasTile("/maps/rock.png"));
}

TEST(displace_mask_holds_hidden_stays_and_a_coarse_mesh_is_warned) {
    Mesh m = planeWithUvs(12);
    m.mask.assign(m.positions.size(), 0.0f);
    for (size_t i = 0; i < m.mask.size(); ++i) m.mask[i] = i % 3 == 0 ? 1.0f : i % 3 == 1 ? 0.5f : 0.0f;
    m.hidden.assign(m.triangles.size(), 0);
    for (size_t t = 0; t < 6; ++t) m.hidden[t] = 1;
    DisplaceSettings s;
    s.strength = 2.0f;
    DisplaceResult r;
    CHECK(displace(m, s, constantMap(1.0f), r));
    size_t hiddenSeen = 0;
    for (size_t i = 0; i < m.positions.size(); ++i) {
        if (m.vertexHidden(uint32_t(i))) { CHECK(r.positions[i] == m.positions[i]); ++hiddenSeen; continue; }
        const float want = (1.0f - m.mask[i]) * 1.0f;
        CHECK(std::abs(along(m, r.positions, i) - want) < 1e-5f);
    }
    CHECK(hiddenSeen > 0);
    // Too coarse: a 256 x 256 map on a 4-triangle-per-cell plane of 16 cells; the message shows what it needs.
    const Mesh coarse = planeWithUvs(4);
    const DisplaceLoader big = [](int, std::string&) { return std::make_shared<GridMap>(256, 256, [](int x, int) { return float(x & 1); }); };
    CHECK(displace(coarse, s, big, r));
    CHECK(r.coarse && r.trianglesNeeded > 100000 && r.warning.find("triangles") != std::string::npos);
    CHECK(r.warning.find("Subdivide") != std::string::npos);
    CHECK(r.moved > 0); // (warned, not refused)
    const Mesh fine = planeWithUvs(40);
    const DisplaceLoader small = [](int, std::string&) { return std::make_shared<GridMap>(16, 16, [](int x, int) { return float(x & 1); }); };
    CHECK(displace(fine, s, small, r));
    CHECK(!r.coarse && r.warning.empty());
    CHECK(displaceSubdivideLevels(100, 100) == 0 && displaceSubdivideLevels(100, 1600) == 2 && displaceSubdivideLevels(100, 1601) == 3);
}

// ---- Files ----

namespace {

float pattern(int x, int y) { return 0.5f + 0.4f * std::sin(float(x) * 0.31f) * std::cos(float(y) * 0.23f); }

void checkMapFile(const std::string& path, int w, int h, float tolerance, const char* what) {
    std::string error;
    const auto src = loadDisplaceSource(path, error);
    if (!src) std::printf("  %s: %s\n", what, error.c_str());
    CHECK(src != nullptr);
    if (!src) return;
    CHECK(src->width() == w && src->height() == h);
    float worst = 0.0f;
    for (int y = 0; y < h && src->height() == h; ++y)
        for (int x = 0; x < w && src->width() == w; ++x) worst = std::max(worst, std::abs(src->texel(x, y) - pattern(x, y)));
    std::printf("  %s: worst error %.6f\n", what, double(worst));
    CHECK(worst <= tolerance);
}

void writeFile(const std::string& path, const std::vector<uint8_t>& bytes) {
    std::ofstream f(path, std::ios::binary);
    f.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}

} // namespace

TEST(displace_reads_png_exr_and_every_tiff_layout_to_the_same_heights) {
    const int w = 37, h = 29;
    std::vector<float> v(size_t(w) * size_t(h));
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) v[size_t(y) * size_t(w) + size_t(x)] = pattern(x, y);
    // PNG, 16 and 8 bit.
    {
        BigPngWriter wr;
        std::string err;
        const std::string p = tempPath("sf_disp_16.png");
        CHECK(wr.open(p, w, h, 1, 16, err));
        for (int y = 0; y < h; ++y) {
            std::vector<uint16_t> row(static_cast<size_t>(w));
            for (int x = 0; x < w; ++x) row[size_t(x)] = uint16_t(std::lround(pattern(x, y) * 65535.0f));
            CHECK(wr.writeRow(row.data(), err));
        }
        CHECK(wr.finish(err));
        checkMapFile(p, w, h, 2e-5f, "png16");
        std::remove(p.c_str());
        BigPngWriter w8;
        const std::string p8 = tempPath("sf_disp_8.png");
        CHECK(w8.open(p8, w, h, 1, 8, err));
        for (int y = 0; y < h; ++y) {
            std::vector<uint8_t> row(static_cast<size_t>(w));
            for (int x = 0; x < w; ++x) row[size_t(x)] = uint8_t(std::lround(pattern(x, y) * 255.0f));
            CHECK(w8.writeRow(row.data(), err));
        }
        CHECK(w8.finish(err));
        checkMapFile(p8, w, h, 1.0f / 255.0f, "png8");
        std::remove(p8.c_str());
    }
    // EXR (float; the values outside 0..1 are kept as they are).
    {
        std::string err;
        const std::string p = tempPath("sf_disp.exr");
        std::vector<float> big = v;
        for (float& f : big) f = f * 3.0f - 1.0f;
        CHECK(saveExr(p, w, h, 1, big, err));
        std::string e2;
        const auto src = loadDisplaceSource(p, e2);
        if (!src) std::printf("  exr: %s\n", e2.c_str());
        CHECK(src != nullptr);
        if (src) {
            CHECK(src->width() == w && src->height() == h);
            float worst = 0.0f;
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x) worst = std::max(worst, std::abs(src->texel(x, y) - (pattern(x, y) * 3.0f - 1.0f)));
            CHECK(worst < 1e-5f);
        }
        std::remove(p.c_str());
    }
    struct Case { const char* name; TiffOpts o; float tol; bool invert; };
    auto mk = [](auto f) { TiffOpts o; f(o); return o; };
    const Case cases[] = {
        {"tiff le 16 strips", mk([](TiffOpts&) {}), 2e-5f, false},
        {"tiff le 16 lzw pred2", mk([](TiffOpts& o) { o.comp = 5; o.pred = 2; }), 2e-5f, false},
        {"tiff be 16 deflate pred2 tiles", mk([](TiffOpts& o) { o.be = true; o.comp = 8; o.pred = 2; o.tile = 16; }), 2e-5f, false},
        {"tiff le 8 packbits", mk([](TiffOpts& o) { o.bits = 8; o.comp = 32773; }), 1.0f / 255.0f, false},
        {"tiff le float deflate pred3", mk([](TiffOpts& o) { o.bits = 32; o.flt = true; o.comp = 8; o.pred = 3; }), 1e-6f, false},
        {"tiff be float lzw", mk([](TiffOpts& o) { o.be = true; o.bits = 32; o.flt = true; o.comp = 5; }), 1e-6f, false},
        {"tiff be float pred3 tiles", mk([](TiffOpts& o) { o.be = true; o.bits = 32; o.flt = true; o.pred = 3; o.comp = 8; o.tile = 16; }), 1e-6f, false},
        {"bigtiff le 16 tiles", mk([](TiffOpts& o) { o.big = true; o.tile = 16; }), 2e-5f, false},
        {"bigtiff be 32-bit int lzw strips", mk([](TiffOpts& o) { o.big = true; o.be = true; o.bits = 32; o.comp = 5; o.pred = 2; }), 1e-6f, false},
        {"tiff rgb 8 deflate pred2", mk([](TiffOpts& o) { o.bits = 8; o.spp = 3; o.comp = 8; o.pred = 2; }), 1.5f / 255.0f, false},
        {"tiff rgba 16 lzw", mk([](TiffOpts& o) { o.spp = 4; o.comp = 5; }), 3e-5f, false},
        {"tiff white-is-zero 16", mk([](TiffOpts& o) { o.photometric = 0; }), 2e-5f, true},
    };
    for (const Case& c : cases) {
        std::vector<float> samples;
        for (float f : v)
            for (int s = 0; s < c.o.spp; ++s) samples.push_back(s == 3 ? 1.0f : c.invert ? 1.0f - f : f);
        const std::string p = tempPath("sf_disp.tif");
        writeFile(p, makeTiff(w, h, samples, c.o));
        checkMapFile(p, w, h, c.tol, c.name);
        std::remove(p.c_str());
    }
}

TEST(displace_lzw_and_packbits_round_trip) {
    std::vector<uint8_t> data(300000);
    uint32_t r = 12345;
    for (size_t i = 0; i < data.size(); ++i) {
        r = r * 1664525u + 1013904223u;
        data[i] = (i / 997) % 3 == 0 ? uint8_t(r >> 24) : uint8_t((i / 7) & 0xFF); // (noise, then runs and repeats)
    }
    for (int pass = 0; pass < 2; ++pass) {
        const std::vector<uint8_t> packed = pass == 0 ? lzwEncode(data) : packBitsEncode(data);
        std::vector<uint8_t> back(data.size(), 0);
        CHECK(pass == 0 ? tiffLzwDecode(packed.data(), packed.size(), back.data(), back.size())
                        : tiffPackBitsDecode(packed.data(), packed.size(), back.data(), back.size()));
        CHECK(back == data);
    }
    // Garbage and cut-off input fail or fill what they can, and never write past the buffer.
    std::vector<uint8_t> junk(2000), out(500);
    for (size_t i = 0; i < junk.size(); ++i) junk[i] = uint8_t(i * 131 + 7);
    (void)tiffLzwDecode(junk.data(), junk.size(), out.data(), out.size());
    (void)tiffPackBitsDecode(junk.data(), junk.size(), out.data(), out.size());
    const std::vector<uint8_t> good = lzwEncode(data);
    std::vector<uint8_t> out2(data.size(), 0);
    (void)tiffLzwDecode(good.data(), good.size() / 2, out2.data(), out2.size());
}

// A tiled TIFF header (little endian, uncompressed, one tile when it fits) with no pixels behind it unless `withData`.
std::vector<uint8_t> hostileTiled(uint32_t w, uint32_t h, uint32_t tw, uint32_t th, int spp, int bits, int sampleFormat = 1) {
    std::vector<uint8_t> b = {'I', 'I', 42, 0};
    auto le16 = [&](uint16_t v) { b.push_back(uint8_t(v & 255)); b.push_back(uint8_t(v >> 8)); };
    auto le32 = [&](uint32_t v) { le16(uint16_t(v & 65535)); le16(uint16_t(v >> 16)); };
    const uint32_t across = (w + tw - 1) / tw, down = (h + th - 1) / th, n = across * down;
    le32(8);
    auto entry = [&](uint16_t tag, uint16_t type, uint32_t cnt, uint32_t v) { le16(tag), le16(type), le32(cnt), le32(v); };
    le16(12);
    entry(256, 4, 1, w), entry(257, 4, 1, h), entry(258, 3, 1, uint32_t(bits)), entry(259, 3, 1, 1), entry(262, 3, 1, 1);
    entry(277, 3, 1, uint32_t(spp)), entry(284, 3, 1, 1), entry(322, 4, 1, tw), entry(323, 4, 1, th), entry(339, 3, 1, uint32_t(sampleFormat));
    const uint32_t here = uint32_t(b.size());
    const uint32_t at = here + 2 * 12 + 4; // the two entries still to write, the next-IFD word, then the arrays
    entry(324, 4, n, at), entry(325, 4, n, at + 4 * n);
    le32(0);
    for (uint32_t i = 0; i < n; ++i) le32(8);
    for (uint32_t i = 0; i < n; ++i) le32(4);
    return b;
}

TEST(displace_tiff_headers_that_ask_for_gigabytes_are_refused_before_allocating) {
    const std::string p = tempPath("sf_disp_hostile.tif");
    std::string err;
    // 65536 wide, four 32-bit samples, tiles 65520 tall, a 130-byte file: the tile row alone would be 64 GiB.
    writeFile(p, hostileTiled(65536, 70000, 16384, 65520, 4, 32));
    CHECK(loadDisplaceSource(p, err) == nullptr && !err.empty());
    err.clear();
    writeFile(p, hostileTiled(65536, 65520, 65520, 65520, 4, 32)); // (one huge tile)
    CHECK(loadDisplaceSource(p, err) == nullptr && !err.empty());
    err.clear();
    writeFile(p, hostileTiled(32, 32, 16, 16, 1, 16, 2)); // signed integers are not read as unsigned
    CHECK(loadDisplaceSource(p, err) == nullptr && err.find("sample format") != std::string::npos);
    std::remove(p.c_str());
}

TEST(displace_damaged_files_and_too_big_maps_are_refused_with_a_message) {
    const int w = 40, h = 40;
    std::vector<float> v(size_t(w) * size_t(h), 0.5f);
    TiffOpts o;
    o.comp = 8;
    std::vector<uint8_t> bytes = makeTiff(w, h, v, o);
    const std::string p = tempPath("sf_disp_bad.tif");
    std::string error;
    // Cut in half: the strips past the end are refused.
    writeFile(p, std::vector<uint8_t>(bytes.begin(), bytes.begin() + long(bytes.size() / 2)));
    CHECK(loadDisplaceSource(p, error) == nullptr && !error.empty());
    // Nothing but a header.
    error.clear();
    writeFile(p, std::vector<uint8_t>(bytes.begin(), bytes.begin() + 8));
    CHECK(loadDisplaceSource(p, error) == nullptr && !error.empty());
    // Not an image.
    error.clear();
    writeFile(p, std::vector<uint8_t>(64, 0x55));
    CHECK(loadDisplaceSource(p, error) == nullptr && !error.empty());
    // One damaged byte at a time over the head of a valid file never crashes.
    for (size_t i = 0; i < std::min<size_t>(bytes.size(), 400); ++i) {
        std::vector<uint8_t> b = bytes;
        b[i] ^= 0xA5;
        writeFile(p, b);
        std::string e;
        (void)loadDisplaceSource(p, e);
    }
    // A map that does not fit the free memory is refused before anything is allocated, with the size.
    writeFile(p, bytes);
    setAvailableMemoryOverride(64 * 1024);
    error.clear();
    CHECK(loadDisplaceSource(p, error) == nullptr);
    CHECK(error.find("memory") != std::string::npos && error.find("free") != std::string::npos);
    setAvailableMemoryOverride(0);
    error.clear();
    CHECK(loadDisplaceSource(p, error) != nullptr);
    if (!error.empty()) std::printf("  %s\n", error.c_str());
    std::remove(p.c_str());
}

TEST(displace_map_command_moves_the_part_in_one_undo_step) {
    const int w = 64;
    const std::string p = tempPath("sf_disp_cmd.png");
    std::string err;
    {
        BigPngWriter wr;
        CHECK(wr.open(p, w, w, 1, 16, err));
        for (int y = 0; y < w; ++y) {
            std::vector<uint16_t> row(static_cast<size_t>(w));
            for (int x = 0; x < w; ++x) row[size_t(x)] = uint16_t(std::lround(float(x) / float(w - 1) * 65535.0f));
            CHECK(wr.writeRow(row.data(), err));
        }
        CHECK(wr.finish(err));
    }
    Document d = makeDoc(planeWithUvs(32));
    const std::vector<vec3> before = d.mesh.positions;
    const std::vector<vec3> normals = d.mesh.normals; // (the move runs along these; the new surface has new ones)
    CommandRegistry reg;
    CHECK(reg.find("displace_map") != nullptr);
    Args a{{"path", p}, {"strength", 2.0}};
    const CommandResult r = reg.execute(d, "displace_map", a);
    std::printf("  %s\n", r.message.c_str());
    CHECK(r.ok);
    CHECK(d.undo.undoCount() == 1);
    for (size_t i = 0; i < before.size(); i += 7) {
        // (the plane's UV: u from its first long axis, as planeWithUvs made it)
        float u = -1.0f;
        for (size_t t = 0; t < d.mesh.triangles.size() && u < 0.0f; ++t)
            for (int k = 0; k < 3; ++k)
                if (d.mesh.triangles[t][k] == i) u = d.mesh.uvs[t * 3 + size_t(k)].x;
        const float fx = std::clamp(u * float(w) - 0.5f, 0.0f, float(w - 1));
        const float want = (fx / float(w - 1) - 0.5f) * 2.0f;
        CHECK(std::abs(glm::dot(d.mesh.positions[i] - before[i], normals[i]) - want) < 5e-4f);
    }
    CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(d.mesh.positions == before);
    CHECK(d.undo.undoCount() == 0);
    // Refusals change nothing: a missing file, and a Part with no UVs.
    CHECK(!reg.execute(d, "displace_map", Args{{"path", tempPath("sf_no_such_map.png")}}).ok);
    Document bare = makeDoc(makeIcosphere(2));
    const CommandResult none = reg.execute(bare, "displace_map", Args{{"path", p}});
    CHECK(!none.ok && none.message.find("UVs") != std::string::npos);
    CHECK(bare.undo.undoCount() == 0 && d.undo.undoCount() == 0);
    std::remove(p.c_str());
}

// 4K and 8K maps always (end to end: file, UVs, normals, one undo step: time and peak memory are printed); SF_BIG_MAPS=1 adds
// the 16K map under the 4 GB bar and SF_BIG_MAPS=32 the 32K map too (heavy.sh / the PC only).
TEST(displace_maps_4k_to_32k_time_and_memory) {
    const char* big = std::getenv("SF_BIG_MAPS");
    for (int side : {4096, 8192, 16384, 32768}) {
        if (side == 16384 && !big) {
            std::printf("  16K and 32K skipped (SF_BIG_MAPS=1: the 16K map; =32: the 32K map too; heavy.sh or the PC)\n");
            break;
        }
        if (side == 32768 && std::string(big) != "32") continue;
        const std::string p = tempPath("sf_disp_big.png");
        std::string err;
        {
            BigPngWriter wr;
            CHECK(wr.open(p, side, side, 1, 16, err));
            std::vector<uint16_t> row(static_cast<size_t>(side));
            for (int y = 0; y < side; ++y) {
                for (int x = 0; x < side; ++x) row[size_t(x)] = uint16_t(((x >> 6) + (y >> 6)) & 1 ? 52000 : 13000);
                CHECK(wr.writeRow(row.data(), err));
            }
            CHECK(wr.finish(err));
        }
        Document d = makeDoc(planeWithUvs(side >= 16384 ? 128 : 256));
        const size_t base = resetPeakResidentBytes();
        CommandRegistry reg;
        const auto t0 = std::chrono::steady_clock::now();
        const CommandResult r = reg.execute(d, "displace_map", Args{{"path", p}, {"strength", 1.0}});
        const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const size_t peak = peakResidentBytes();
        std::printf("  %d x %d 16-bit: %.2f s, peak %.2f GB (before: %.2f GB): %s\n", side, side, secs, double(peak) / 1073741824.0,
                    double(base) / 1073741824.0, r.message.c_str());
        CHECK(r.ok);
        CHECK(d.undo.undoCount() == 1);
        if (side >= 16384) CHECK(peak < size_t(4) << 30);
        std::remove(p.c_str());
    }
}

TEST(alpha_images_over_2048_have_filtered_levels_for_points_that_lie_apart) {
    const int side = 4608; // one level between it and the 2048 copy
    const std::string p = tempPath("sf_alpha_mip.png");
    std::string err;
    {
        BigPngWriter wr;
        CHECK(wr.open(p, side, side, 1, 16, err));
        std::vector<uint16_t> row(static_cast<size_t>(side));
        for (int y = 0; y < side; ++y) {
            for (int x = 0; x < side; ++x) row[size_t(x)] = (x & 1) ? 65535 : 0;
            CHECK(wr.writeRow(row.data(), err));
        }
        CHECK(wr.finish(err));
    }
    BrushAlpha a;
    CHECK(BrushAlpha::fromFile(p, "stripes", false, a, err));
    CHECK(a.full != nullptr && a.mips.size() == 1 && a.mips[0]->width() == 2304);
    for (int x : {1000, 1001, 2000, 3001}) {
        const float u = (float(x) + 0.5f) / float(side) * 2.0f - 1.0f;
        CHECK(a.sample(u, 0.1f, 1e-4f) == ((x & 1) ? 1.0f : 0.0f) || std::abs(a.sample(u, 0.1f, 1e-4f) - float(x & 1)) < 0.001f); // one texel apart or less: the image
        CHECK(std::abs(a.sample(u, 0.1f, 2.0f / float(side) * 2.0f) - 0.5f) < 0.02f);  // two texels apart: the level
        CHECK(std::abs(a.sample(u, 0.1f, 40.0f / float(side)) - 0.5f) < 0.2f);         // many: the copy (a 3 x 3 box: 1/3 or 2/3 of 1-pixel stripes)
    }
    std::remove(p.c_str());
}

TEST(alpha_images_over_2048_keep_full_resolution_for_the_brush) {
    const int side = 4096;
    const std::string p = tempPath("sf_alpha_4k.png");
    std::string err;
    {
        BigPngWriter wr;
        CHECK(wr.open(p, side, side, 1, 16, err));
        std::vector<uint16_t> row(static_cast<size_t>(side));
        for (int y = 0; y < side; ++y) {
            for (int x = 0; x < side; ++x) row[size_t(x)] = (x & 1) ? 65535 : 0; // one-pixel stripes: gone in any downscale
            CHECK(wr.writeRow(row.data(), err));
        }
        CHECK(wr.finish(err));
    }
    BrushAlpha a;
    CHECK(BrushAlpha::fromFile(p, "stripes", false, a, err));
    CHECK(a.full != nullptr);
    CHECK(a.width <= 2048 && a.height <= 2048 && a.values.size() == size_t(a.width) * size_t(a.height)); // (the preview copy)
    // The stamp's texel centres: u = ((x + 0.5) / side - 0.5) x 2.
    auto atX = [&](int x) { return a.sample((float(x) + 0.5f) / float(side) * 2.0f - 1.0f, 0.1f, 1e-4f); };
    CHECK(atX(1001) > 0.999f && atX(1000) < 0.001f);
    CHECK(std::abs(a.values[size_t(a.width) * 10 + 500] - 0.5f) < 0.01f); // (the preview is the 2 x 2 average)
    // Points several texels apart read the detail averaged out, not one texel of it (moire): 1-pixel stripes show 0.5 from 2 texels
    // up; and a caller that gives no spacing gets the preview, as before.
    for (int x : {1000, 1001, 1500, 2501}) {
        const float u = (float(x) + 0.5f) / float(side) * 2.0f - 1.0f;
        CHECK(std::abs(a.sample(u, 0.1f, 16.0f / float(side)) - 0.5f) < 0.01f);
        CHECK(std::abs(a.sample(u, 0.1f) - 0.5f) < 0.01f);
    }
    BrushAlpha inv;
    CHECK(BrushAlpha::fromFile(p, "stripes", true, inv, err));
    CHECK(inv.sample((1001.5f / float(side)) * 2.0f - 1.0f, 0.1f, 1e-4f) < 0.001f);
    BrushAlpha copy = a; // (copies share the pixels)
    CHECK(copy.full.get() == a.full.get());
    // A float map outside 0..1 is stretched to its own range, as for the smaller ones.
    const int fs = 2304;
    std::vector<float> px(size_t(fs) * size_t(fs));
    for (int y = 0; y < fs; ++y)
        for (int x = 0; x < fs; ++x) px[size_t(y) * size_t(fs) + size_t(x)] = float(x % 5) - 1.0f; // -1 .. 3
    const std::string pe = tempPath("sf_alpha_big.exr");
    CHECK(saveExr(pe, fs, fs, 1, px, err));
    BrushAlpha e;
    CHECK(BrushAlpha::fromFile(pe, "range", false, e, err));
    CHECK(e.full != nullptr);
    CHECK(std::abs(e.sample((7.5f / float(fs)) * 2.0f - 1.0f, 0.0f, 1e-4f) - 0.5f) < 1e-3f); // texel 7: 7 % 5 - 1 = 1, in -1..3 -> 0.5
    std::remove(p.c_str());
    std::remove(pe.c_str());
}
