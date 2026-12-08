// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Apply Displacement Map (core/DisplaceMap.h).
#include "core/DisplaceMap.h"

#include "core/BigImageFormats.h"
#include "core/Deform.h"
#include "core/Document.h"
#include "core/Uv.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>

namespace sf {

namespace {

using glm::vec2;
using glm::vec3;

constexpr uint64_t kMaxSubdivideTrianglesHere = 50'000'000; // Commands.cpp's cap for the subdivide command

float cleanTexel(float v, float fallback) { return std::isfinite(v) ? v : fallback; }

// The tile and in-tile UVs the triangle `t` samples: its UV centre's tile (UDIM), or the one plain map.
int triangleTile(const Mesh& m, uint32_t t, bool udim) {
    if (!udim) return 1001;
    const vec2 c = (m.uvs[size_t(t) * 3] + m.uvs[size_t(t) * 3 + 1] + m.uvs[size_t(t) * 3 + 2]) * (1.0f / 3.0f);
    return udimTile(c);
}

std::string countText(uint64_t n) {
    char b[48];
    if (n >= 1'000'000'000) std::snprintf(b, sizeof b, "%.1f billion", double(n) / 1e9);
    else if (n >= 1'000'000) std::snprintf(b, sizeof b, "%.1f million", double(n) / 1e6);
    else if (n >= 10'000) std::snprintf(b, sizeof b, "%.0f thousand", double(n) / 1e3);
    else std::snprintf(b, sizeof b, "%llu", static_cast<unsigned long long>(n));
    return b;
}

} // namespace

float displaceSample(const DisplaceSource& map, float u, float v, bool wrap) {
    const int w = map.width(), h = map.height();
    if (w <= 0 || h <= 0) return 0.0f;
    if (wrap && (u < 0.0f || u > 1.0f)) u -= std::floor(u);
    if (wrap && (v < 0.0f || v > 1.0f)) v -= std::floor(v);
    // Texel centres at (i + 0.5) / size; row 0 is the top (v = 1).
    const float fx = std::clamp(u * float(w) - 0.5f, 0.0f, float(w - 1));
    const float fy = std::clamp((1.0f - v) * float(h) - 0.5f, 0.0f, float(h - 1));
    const int x0 = int(fx), y0 = int(fy);
    const int x1 = std::min(x0 + 1, w - 1), y1 = std::min(y0 + 1, h - 1);
    const float tx = fx - float(x0), ty = fy - float(y0);
    const float a = map.texel(x0, y0), b = map.texel(x1, y0), c = map.texel(x0, y1), d = map.texel(x1, y1);
    return (a + (b - a) * tx) * (1.0f - ty) + (c + (d - c) * tx) * ty;
}

std::vector<int> displaceTiles(const Mesh& m, bool udim) {
    if (!udim || m.uvs.size() != m.triangles.size() * 3) return {1001};
    std::vector<int> tiles;
    for (uint32_t t = 0; t < m.triangles.size(); ++t) tiles.push_back(triangleTile(m, t, true));
    std::sort(tiles.begin(), tiles.end());
    tiles.erase(std::unique(tiles.begin(), tiles.end()), tiles.end());
    if (tiles.empty()) tiles.push_back(1001);
    return tiles;
}

namespace {

// The span [b, e) of `path` holding the tile number to replace, or b == e when there is none.
std::pair<size_t, size_t> tileSpan(const std::string& path) {
    const size_t token = path.find("<UDIM>");
    if (token != std::string::npos) return {token, token + 6};
    const size_t dot = path.find_last_of("/\\");
    const size_t from = dot == std::string::npos ? 0 : dot + 1;
    for (size_t i = path.size(); i-- > from + 3;) {
        const size_t b = i - 3; // [b, i + 1) would be four digits
        if (i + 1 > path.size() || b < from) continue;
        bool digits = true;
        for (size_t k = b; k <= i; ++k) digits = digits && path[k] >= '0' && path[k] <= '9';
        if (!digits) continue;
        if (b > from && path[b - 1] >= '0' && path[b - 1] <= '9') continue;
        if (i + 1 < path.size() && path[i + 1] >= '0' && path[i + 1] <= '9') continue;
        if (path[b] != '1') continue;
        return {b, i + 1};
    }
    return {0, 0};
}

} // namespace

bool displacePathHasTile(const std::string& path) {
    const auto s = tileSpan(path);
    return s.first != s.second;
}

std::string displaceTilePath(const std::string& path, int tile) {
    const auto s = tileSpan(path);
    if (s.first == s.second) return {};
    return path.substr(0, s.first) + std::to_string(tile) + path.substr(s.second);
}

int displaceSubdivideLevels(uint64_t triangles, uint64_t needed) {
    int levels = 0;
    uint64_t t = std::max<uint64_t>(triangles, 1);
    while (t < needed && t * 4 <= kMaxSubdivideTrianglesHere && levels < 4) t *= 4, ++levels;
    return levels;
}

bool displaceMapPositions(const Mesh& m, const DisplaceSettings& s, const DisplaceLoader& load, DisplaceResult& out,
                          std::string& error) {
    out = {};
    const size_t nv = m.positions.size(), nt = m.triangles.size();
    if (nv == 0 || nt == 0) {
        error = "The active Part is empty";
        return false;
    }
    if (m.uvs.size() != nt * 3) {
        error = "The Part has no UVs: unwrap it first (UV Editor > Unwrap)";
        return false;
    }
    if (m.normals.size() != nv) {
        error = "The Part has no normals yet";
        return false;
    }
    // Triangles of each tile, and the UV area they cover (for the "too coarse" check).
    std::map<int, std::vector<uint32_t>> byTile;
    std::map<int, double> area;
    for (uint32_t t = 0; t < nt; ++t) {
        if (m.triangleHidden(t)) continue;
        const int tile = triangleTile(m, t, s.udim);
        byTile[tile].push_back(t);
        const vec2 a = m.uvs[size_t(t) * 3], b = m.uvs[size_t(t) * 3 + 1], c = m.uvs[size_t(t) * 3 + 2];
        area[tile] += 0.5 * std::abs(double(b.x - a.x) * double(c.y - a.y) - double(c.x - a.x) * double(b.y - a.y));
    }
    if (byTile.empty()) {
        error = "Every face is hidden";
        return false;
    }

    std::vector<float> sum(nv, 0.0f);
    std::vector<uint32_t> count(nv, 0);
    std::string firstError;
    std::vector<float> cornerValue;
    for (const auto& [tile, tris] : byTile) {
        std::string err;
        std::shared_ptr<const DisplaceSource> map = load(tile, err);
        if (!map || map->width() <= 0 || map->height() <= 0) {
            ++out.tilesMissing;
            if (firstError.empty()) firstError = err.empty() ? "Cannot read the map" : err;
            continue;
        }
        ++out.tilesUsed;
        const uint64_t texels = uint64_t(map->width()) * uint64_t(map->height());
        const double a = std::min(area[tile], 1.0e6);
        out.mapTexels += uint64_t(double(texels) * std::min(a, 1.0));
        out.trianglesNeeded += uint64_t(2.0 * double(texels) * std::min(a, 1.0));
        const bool wrap = !s.udim;
        const vec2 origin = s.udim ? udimOrigin(tile) : vec2(0.0f);
        cornerValue.assign(tris.size() * 3, 0.0f);
        const float mid = s.midlevel;
        poolFor(tris.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i)
                for (int k = 0; k < 3; ++k) {
                    const vec2 uv = m.uvs[size_t(tris[i]) * 3 + size_t(k)] - origin;
                    cornerValue[i * 3 + size_t(k)] = cleanTexel(displaceSample(*map, uv.x, uv.y, wrap), mid);
                }
        }, 2048);
        for (size_t i = 0; i < tris.size(); ++i)
            for (int k = 0; k < 3; ++k) {
                const uint32_t v = m.triangles[tris[i]][k];
                sum[v] += cornerValue[i * 3 + size_t(k)];
                ++count[v];
            }
        map.reset(); // (this tile's map goes before the next is read)
    }
    if (out.tilesUsed == 0) {
        error = firstError.empty() ? "Cannot read the map" : firstError;
        return false;
    }

    out.positions = m.positions;
    const bool masked = m.hasMask(), hidden = m.hasHidden();
    const float mid = s.midlevel, strength = s.strength;
    std::vector<uint8_t> did(nv, 0);
    poolFor(nv, [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            if (!count[i] || (hidden && m.vertexHidden(uint32_t(i)))) continue;
            const float w = masked ? 1.0f - m.mask[i] : 1.0f;
            if (w <= 0.0f) continue;
            const float h = (sum[i] / float(count[i]) - mid) * strength * w;
            if (h == 0.0f) continue;
            out.positions[i] += m.normals[i] * h;
            did[i] = 1;
        }
    }, 4096);
    for (uint8_t d : did) out.moved += d;

    // Too coarse: a vertex shows one texel, so a mesh with an eighth of the triangles the map has texels loses detail.
    if (out.trianglesNeeded > 0 && uint64_t(nt) * 8 < out.trianglesNeeded) {
        out.coarse = true;
        const int levels = displaceSubdivideLevels(nt, out.trianglesNeeded);
        out.warning = "The mesh has " + countText(nt) + " triangles; this map would show all of its detail with about " +
                      countText(out.trianglesNeeded) + ".";
        if (levels > 0) out.warning += " Subdivide " + std::to_string(levels) + (levels == 1 ? " level" : " levels") + " first for more detail.";
    }
    if (out.tilesMissing > 0)
        out.warning += (out.warning.empty() ? "" : " ") + std::to_string(out.tilesMissing) +
                       (out.tilesMissing == 1 ? " UDIM tile has" : " UDIM tiles have") + " no readable map and stay flat (" + firstError + ").";
    return true;
}

namespace {

// A map held at its file's depth in 256 x 256 tiles (core/BigImage.h): 16K at 16 bits is 512 MB, never a float copy.
class TiledSource final : public DisplaceSource {
public:
    std::shared_ptr<TiledChannel> channel;
    int width() const override { return channel->width(); }
    int height() const override { return channel->height(); }
    float texel(int x, int y) const override { return channel->texel(x, y); }
};

} // namespace

std::shared_ptr<const DisplaceSource> loadDisplaceSource(const std::string& path, std::string& error) {
    auto source = std::make_shared<TiledSource>();
    source->channel = loadHeightChannel(path, error);
    if (!source->channel) return nullptr;
    return source;
}

void registerDisplaceCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;
    reg.add({"displace_map",
             "Apply Displacement Map: move the active Part's vertices along their normals by a height map read through "
             "the Part's UVs: height = (texel - midlevel) x strength. 8- and 16-bit PNG, 16- and 32-bit float EXR and "
             "TIFF; maps up to 16K or 32K a side are read at their own bit depth, a tile at a time. A UDIM set (a path "
             "with <UDIM> in it, or a 1001 number) gives each tile its own map. Respects the mask and hidden faces. One "
             "undo step. Warns, without failing, when the mesh has too few triangles for the map (subdivide first).",
             {{"path", T::String, "The height map: png, exr, tif/tiff (jpg and others as 8-bit). For UDIM, a path with <UDIM> or one tile's number.", true},
              {"strength", T::Number, "Scene units from midlevel to white (negative: inside out). Default 2% of the Part's size.", false},
              {"midlevel", T::Number, "The texel value that does not move the surface: 0.5 (default), or 0 for a 0..1 map that only rises.", false},
              {"udim", T::Bool, "Read the path as a UDIM set (default: when it has <UDIM>, or a tile number and the UVs span several tiles).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 Mesh& m = doc.mesh;
                 if (m.vertexCount() == 0) return {false, "Displacement Map: the active Part is empty"};
                 if (doc.sculptor.strokeActive()) return {false, "Displacement Map: finish the stroke first"};
                 const std::string path = argString(a, "path");
                 if (path.empty()) return {false, "Displacement Map: give the map's path"};
                 if (m.micro) return {false, "Displacement Map works on the base mesh: delete or bake the micro level first"};
                 if (!m.hasUvs()) return {false, "Displacement Map: the Part has no UVs (UV Editor > Unwrap first)"};
                 DisplaceSettings s;
                 s.path = path;
                 s.midlevel = float(argNumber(a, "midlevel", 0.5));
                 const float diag = glm::length(m.bounds().extent());
                 s.strength = float(argNumber(a, "strength", 0.02 * double(diag)));
                 const bool token = displacePathHasTile(path);
                 const bool explicitToken = path.find("<UDIM>") != std::string::npos;
                 s.udim = a.count("udim") ? argBool(a, "udim", false) : (token && (explicitToken || displaceTiles(m, true).size() > 1));
                 if (s.udim && !token) return {false, "Displacement Map: a UDIM set needs <UDIM> or a tile number (1001) in the path"};
                 std::string error;
                 if (!canDeformActivePart(doc, "Displacement Map", error)) return {false, error};
                 const DisplaceLoader load = [&](int tile, std::string& err) {
                     return loadDisplaceSource(s.udim ? displaceTilePath(path, tile) : path, err);
                 };
                 DisplaceResult r;
                 if (!displaceMapPositions(m, s, load, r, error)) return {false, "Displacement Map: " + error};
                 const size_t moved = commitDeformedPositions(doc, r.positions, "Displacement Map", true, error);
                 if (!moved && !r.moved) return {false, error.empty() ? "Displacement Map: nothing moved (flat map, zero strength or everything masked)" : error};
                 std::string msg = "Displacement Map moved " + std::to_string(moved) + " vertices" +
                                   (r.tilesUsed > 1 ? " from " + std::to_string(r.tilesUsed) + " UDIM tiles" : std::string());
                 if (!r.warning.empty()) msg += ". " + r.warning;
                 return {true, msg};
             }});
}

} // namespace sf
