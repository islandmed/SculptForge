// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Paint layers (core/PaintLayer.h) travel as their own colour attributes in GLB (`_PAINT_BASE`, `_PAINT_<k>_<NAME>`), USD (vertex
// primvars `sculptforge_paintBase` / `sculptforge_paint<k>`) and PLY (float `paint<k>_*` columns), beside the flattened colour
// (COLOR_0, displayColor, red/green/blue). Export, import: the same layers in the same order, with the same names, opacity, blend
// mode, visibility and lock, and the same per-vertex colour and coverage (the float formats exactly), on a dense curved mesh with
// UV seams, names with spaces and non-ASCII, a hidden layer, a locked one and partial coverage.
#include "TestHarness.h"

#include "core/PaintLayer.h"
#include "core/Primitives.h"
#include "io/GltfIO.h"
#include "io/PlyIO.h"
#include "io/UsdIO.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>

using namespace sf;

namespace {

constexpr float kTol = 1e-6f;

// A longitude unwrap: the triangles across the +X meridian give their seam vertices two UVs (GLB splits them, the import welds).
void unwrap(Mesh& m) {
    m.uvs.clear();
    for (const auto& t : m.triangles) {
        glm::vec2 uv[3];
        float u[3];
        for (int k = 0; k < 3; ++k) {
            const glm::vec3 p = glm::normalize(m.positions[t[k]]);
            u[k] = std::atan2(p.z, p.x) / (2.0f * glm::pi<float>()) + 0.5f;
            uv[k] = {u[k], std::asin(std::clamp(p.y, -1.0f, 1.0f)) / glm::pi<float>() + 0.5f};
        }
        const float lo = std::min({u[0], u[1], u[2]}), hi = std::max({u[0], u[1], u[2]});
        if (hi - lo > 0.5f)
            for (int k = 0; k < 3; ++k)
                if (u[k] < 0.5f) uv[k].x += 1.0f;
        for (int k = 0; k < 3; ++k) m.uvs.push_back(uv[k]);
    }
}

Mesh makePainted(bool withUvs) {
    Mesh m = makeIcosphere(4, 0.8f); // 2562 vertices
    for (auto& p : m.positions) p.y *= 1.3f;
    m.recomputeAllNormals();
    if (withUvs) unwrap(m);
    m.colors.assign(m.vertexCount(), glm::vec3(0.6f, 0.5f, 0.4f));
    addPaintLayer(m, "Skin tone");
    addPaintLayer(m, "Ünïcode ✓ \"freckles\"");
    addPaintLayer(m, "Hidden dirt");
    for (size_t k = 0; k < m.paintLayers.size(); ++k) {
        PaintLayer& l = m.paintLayers[k];
        for (uint32_t v = 0; v < m.vertexCount(); ++v) {
            const glm::vec3 p = m.positions[v];
            l.color[v] = glm::clamp(glm::vec3(0.5f + 0.5f * std::sin(4.0f * p.y + float(k)), 0.5f + 0.5f * std::cos(3.0f * p.x),
                                              0.25f + 0.1f * float(k) + 0.1f * p.z),
                                    0.0f, 1.0f);
            l.alpha[v] = k == 0 ? 1.0f : k == 1 ? std::clamp(p.x + 0.3f, 0.0f, 1.0f) : (p.y > 0.0f ? 0.37f : 0.0f);
        }
    }
    m.paintLayers[0].opacity = 0.8f;
    m.paintLayers[1].opacity = 0.65f;
    m.paintLayers[1].blend = BlendMode::Multiply;
    m.paintLayers[1].locked = true;
    m.paintLayers[2].blend = BlendMode::SoftLight;
    m.paintLayers[2].visible = false;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) m.paintBase[v] = glm::vec3(0.2f + 0.001f * float(v % 500), 0.4f, 0.9f);
    compositePaintAll(m);
    return m;
}

void samePaint(const Mesh& want, const Mesh& got, const char* label) {
    CHECK(hasPaintLayers(got));
    CHECK(got.vertexCount() == want.vertexCount());
    CHECK(got.paintLayers.size() == want.paintLayers.size());
    if (!hasPaintLayers(got) || got.vertexCount() != want.vertexCount() || got.paintLayers.size() != want.paintLayers.size()) {
        std::printf("  %s: %zu vertices / %zu layers, wanted %zu / %zu\n", label, size_t(got.vertexCount()), got.paintLayers.size(),
                    size_t(want.vertexCount()), want.paintLayers.size());
        return;
    }
    bool names = true, settings = true;
    float worstBase = 0.0f, worstColor = 0.0f, worstAlpha = 0.0f, worstFlat = 0.0f;
    for (size_t k = 0; k < want.paintLayers.size(); ++k) {
        const PaintLayer &w = want.paintLayers[k], &g = got.paintLayers[k];
        names &= g.name == w.name;
        if (g.name != w.name) std::printf("  %s: layer %zu is \"%s\", wanted \"%s\"\n", label, k + 1, g.name.c_str(), w.name.c_str());
        settings &= std::abs(g.opacity - w.opacity) <= kTol && g.blend == w.blend && g.visible == w.visible && g.locked == w.locked;
        for (uint32_t v = 0; v < want.vertexCount(); ++v) {
            worstColor = std::max(worstColor, glm::length(g.color[v] - w.color[v]));
            worstAlpha = std::max(worstAlpha, std::abs(g.alpha[v] - w.alpha[v]));
        }
    }
    for (uint32_t v = 0; v < want.vertexCount(); ++v) {
        worstBase = std::max(worstBase, glm::length(got.paintBase[v] - want.paintBase[v]));
        worstFlat = std::max(worstFlat, glm::length(got.colors[v] - want.colors[v]));
    }
    if (!names || !settings || worstBase > kTol || worstColor > kTol || worstAlpha > kTol || worstFlat > 1e-5f)
        std::printf("  %s: names %d, settings %d, base err %.3g, colour err %.3g, alpha err %.3g, flattened err %.3g\n", label,
                    int(names), int(settings), double(worstBase), double(worstColor), double(worstAlpha), double(worstFlat));
    CHECK(names);
    CHECK(settings);
    CHECK(worstBase <= kTol);
    CHECK(worstColor <= kTol);
    CHECK(worstAlpha <= kTol);
    CHECK(worstFlat <= 1e-5f); // the flattened colour is recomposited from the float layers
}

std::string slurp(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

} // namespace

TEST(paint_layers_export_glb) {
    for (bool uvs : {false, true}) {
        const Mesh m = makePainted(uvs);
        const std::string path = tempPath("sf_paint_attrs.glb");
        std::string error;
        CHECK(saveGlb(path, m, "Body", error));
        // The layers are attributes of their own (custom semantics start with an underscore), the flattened colour stays COLOR_0.
        const std::string file = slurp(path);
        CHECK(file.find("\"_PAINT_BASE\"") != std::string::npos);
        CHECK(file.find("\"_PAINT_1_SKIN_TONE\"") != std::string::npos);
        CHECK(file.find("\"_PAINT_3_HIDDEN_DIRT\"") != std::string::npos);
        CHECK(file.find("\"COLOR_0\"") != std::string::npos);
        Mesh back;
        CHECK(loadGltf(path, back, error));
        samePaint(m, back, uvs ? "glb (uv seams)" : "glb");
        std::filesystem::remove(path);
    }
}

TEST(paint_layers_export_usd) {
    const Mesh m = makePainted(true);
    for (const char* name : {"sf_paint_attrs.usda", "sf_paint_attrs.usdz"}) {
        const std::string path = tempPath(name);
        std::string error;
        CHECK(saveUsd(path, &m, nullptr, "Body", error));
        Mesh back;
        SplatCloud splats;
        CHECK(loadUsd(path, back, splats, error));
        samePaint(m, back, name);
        std::filesystem::remove(path);
    }
}

TEST(paint_layers_export_ply) {
    const Mesh m = makePainted(false);
    const std::string path = tempPath("sf_paint_attrs.ply");
    std::string error;
    CHECK(savePlyMesh(path, m, error));
    Mesh back;
    SplatCloud splats;
    PlyContent content = PlyContent::Splats;
    CHECK(loadPly(path, back, splats, content, error));
    CHECK(content == PlyContent::Mesh);
    samePaint(m, back, "ply");
    std::filesystem::remove(path);
}

TEST(paint_layers_export_plain_paint_has_no_layer_attributes) {
    Mesh m = makeIcosphere(2, 0.8f);
    m.colors.assign(m.vertexCount(), glm::vec3(0.3f, 0.5f, 0.7f));
    std::string error;
    const std::string glb = tempPath("sf_paint_plain.glb"), ply = tempPath("sf_paint_plain.ply");
    CHECK(saveGlb(glb, m, "Plain", error));
    CHECK(slurp(glb).find("_PAINT") == std::string::npos);
    CHECK(savePlyMesh(ply, m, error));
    CHECK(slurp(ply).find("paint0_") == std::string::npos);
    Mesh back;
    CHECK(loadGltf(glb, back, error));
    CHECK(!hasPaintLayers(back));
    CHECK(back.colors.size() == back.vertexCount());
    std::filesystem::remove(glb);
    std::filesystem::remove(ply);
}

namespace {

void checkPaintFinite(const Mesh& back) {
    CHECK(hasPaintLayers(back) && back.paintLayers.size() == 3);
    if (!hasPaintLayers(back) || back.paintLayers.size() != 3) return;
    bool finite = std::isfinite(back.paintLayers[1].opacity);
    for (uint32_t v = 0; v < back.vertexCount(); ++v) {
        for (const PaintLayer& l : back.paintLayers) finite &= std::isfinite(glm::dot(l.color[v], l.color[v]) + l.alpha[v]);
        finite &= std::isfinite(glm::dot(back.paintBase[v], back.paintBase[v]) + glm::dot(back.colors[v], back.colors[v]));
    }
    CHECK(finite);
}

// Writes `value` over number `index` of the array attribute `name` in .usda text (tuples count number by number).
bool setUsdNumber(std::string& text, const std::string& name, int index, const std::string& value) {
    size_t at = text.find(name + " = [");
    if (at == std::string::npos) return false;
    at = text.find('[', at + name.size()) + 1;
    for (;; --index) {
        at = text.find_first_not_of("(), \n", at);
        const size_t end = text.find_first_of("(), ]\n", at);
        if (at == std::string::npos || end == std::string::npos) return false;
        if (index == 0) {
            text.replace(at, end - at, value);
            return true;
        }
        at = end;
    }
}

} // namespace

TEST(paint_layers_import_non_finite_values_get_a_default) {
    Mesh m = makePainted(false);
    const float nan = std::numeric_limits<float>::quiet_NaN(); // binary PLY carries it as it is
    m.paintBase[0].x = nan;
    m.paintLayers[0].color[1].y = nan;
    m.paintLayers[0].alpha[2] = nan;
    m.paintLayers[1].opacity = nan;
    const std::string path = tempPath("sf_paint_nan.ply");
    std::string error;
    CHECK(savePlyMesh(path, m, error));
    Mesh back;
    SplatCloud splats;
    PlyContent content = PlyContent::Splats;
    CHECK(loadPly(path, back, splats, content, error));
    checkPaintFinite(back);
    std::filesystem::remove(path);
}

TEST(paint_layers_import_usd_non_finite_values_get_a_default) {
    // Our writer never puts an infinity in a file (it writes 0), so the text is edited by hand, as another program's could be.
    // Coverage and opacity are clamped by the reader first, so an infinity there reads as 1; the colours are what the filter saves.
    const Mesh m = makePainted(false);
    const std::string path = tempPath("sf_paint_inf.usda");
    std::string error;
    CHECK(saveUsd(path, &m, nullptr, "Body", error));
    std::string text = slurp(path);
    CHECK(setUsdNumber(text, "primvars:sculptforge_paintBase", 0, "inf"));
    CHECK(setUsdNumber(text, "primvars:sculptforge_paint1", 5, "1e999")); // the second vertex's green
    CHECK(setUsdNumber(text, "primvars:sculptforge_paint1", 11, "inf"));  // the third vertex's coverage
    CHECK(setUsdNumber(text, "sculptforge:paintLayerOpacity", 1, "1e999"));
    std::ofstream(path, std::ios::binary) << text;
    Mesh back;
    SplatCloud splats;
    CHECK(loadUsd(path, back, splats, error));
    checkPaintFinite(back);
    std::filesystem::remove(path);
}

TEST(paint_layers_import_usd_flags_out_of_range) {
    const Mesh m = makePainted(false);
    const std::string path = tempPath("sf_paint_flags.usda");
    std::string error;
    CHECK(saveUsd(path, &m, nullptr, "Body", error));
    std::string text = slurp(path);
    const size_t at = text.find("sculptforge:paintLayerFlags = [");
    CHECK(at != std::string::npos);
    if (at == std::string::npos) return;
    const size_t open = text.find('[', text.find('=', at)), close = text.find(']', open);
    text.replace(open + 1, close - open - 1, "inf, 1e300, -5"); // ("nan" reads as 0, a real value: hidden)
    std::ofstream(path, std::ios::binary) << text;
    Mesh back;
    SplatCloud splats;
    CHECK(loadUsd(path, back, splats, error));
    CHECK(back.paintLayers.size() == 3);
    for (const PaintLayer& l : back.paintLayers) CHECK(l.visible && !l.locked); // the default: visible, not locked
    std::filesystem::remove(path);
}
