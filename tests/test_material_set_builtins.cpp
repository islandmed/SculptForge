// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The bundled material sets (core/MaterialSetBuiltins.cpp, assets/materials/sets): every one loads as a built-in with
// its images, packs into planes, and tiles: the step across the wrap (last column to first, last row to first) is no
// bigger than the steps inside the image, and the normal map averages to straight up (a tilted average shades a
// whole Part as if lit from one side).
#include "TestHarness.h"

#include "core/Image.h"
#include "core/MaterialSet.h"
#include "core/MaterialSetPreview.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace sf;

namespace {

const char* const kBundled[] = {"clay", "bronze", "worn_stone", "marble", "wood", "leather", "rusty_metal", "linen", "gold", "granite", "terracotta", "bark"};

// Mean absolute step of `plane` (component c) between neighbouring texels: across the wrap, and inside the image.
void steps(const MaterialSetPlanes& p, const std::vector<uint8_t>& plane, int c, bool alongX, double& wrap, double& inside) {
    const int n = alongX ? p.width : p.height, m = alongX ? p.height : p.width;
    wrap = inside = 0.0;
    for (int j = 0; j < m; ++j) {
        const auto at = [&](int i) { return double(alongX ? p.texel(plane, i, j)[c] : p.texel(plane, j, i)[c]); };
        wrap += std::abs(at(n - 1) - at(0));
        for (int i = 0; i + 1 < n; ++i) inside += std::abs(at(i + 1) - at(i));
    }
    wrap /= m;
    inside /= double(m) * (n - 1);
}

} // namespace

TEST(material_set_bundled_sets_load_and_tile_invariant) {
    refreshMaterialSets();
    for (const char* id : kBundled) {
        const MaterialSet* set = findMaterialSet(id);
        CHECK(set != nullptr);
        if (!set) {
            std::printf("  missing bundled set %s\n", id);
            continue;
        }
        CHECK(set->builtin && set->folder.empty() && !set->name.empty() && !set->description.empty());
        CHECK(set->license == "CC0 1.0" && set->source.rfind("https://", 0) == 0);
        CHECK(set->hasImage(Channel::BaseColor) && set->hasImage(Channel::Normal) && set->hasImage(Channel::Roughness));
        CHECK(set->params.tileScale > 0.0f && !set->normalGreenDown);
        std::string err;
        const std::shared_ptr<const MaterialSetPlanes> p = materialSetPlanes(id, err);
        CHECK(p != nullptr);
        if (!p) {
            std::printf("  %s: %s\n", id, err.c_str());
            continue;
        }
        CHECK(p->width == 512 && p->height == 512);
        // Seamless: the wrap step is within twice the mean step inside (a seam is many times larger).
        for (int axis = 0; axis < 2; ++axis)
            for (int c = 0; c < 3; ++c) {
                double wrap = 0.0, inside = 0.0;
                steps(*p, p->color, c, axis == 0, wrap, inside);
                if (wrap > 2.0 * inside + 0.01) std::printf("  %s colour %d axis %d: wrap %.4f inside %.4f\n", id, c, axis, wrap, inside);
                CHECK(wrap <= 2.0 * inside + 0.01);
                steps(*p, p->normal, c, axis == 0, wrap, inside);
                CHECK(wrap <= 2.0 * inside + 0.01);
            }
        // The normal map's average leans less than 3 degrees from straight up.
        double nx = 0.0, ny = 0.0, nz = 0.0;
        for (int y = 0; y < p->height; ++y)
            for (int x = 0; x < p->width; ++x) {
                const glm::vec4 t = p->texel(p->normal, x, y);
                nx += t.x * 2.0 - 1.0;
                ny += t.y * 2.0 - 1.0;
                nz += t.z * 2.0 - 1.0;
            }
        const double lean = std::atan2(std::sqrt(nx * nx + ny * ny), nz) * 180.0 / 3.14159265358979;
        if (lean >= 3.0) std::printf("  %s normal leans %.2f degrees\n", id, lean);
        CHECK(lean < 3.0);
    }
}

// The Library's sphere pictures (core/MaterialSetPreview.h): a round, anti-aliased ball (transparent corners, opaque
// centre, partial coverage only on the rim), lit (not black, not blown out). SF_MATSET_PREVIEW_DIR=<dir> writes them
// as PNGs to look at.
TEST(material_set_preview_sphere) {
    MaterialPreviewLight light;
    std::string err;
    CHECK(buildMaterialPreviewLight(light, err));
    if (!light.valid()) {
        std::printf("  light: %s\n", err.c_str());
        return;
    }
    const char* dir = std::getenv("SF_MATSET_PREVIEW_DIR");
    constexpr int S = 96;
    for (const char* id : kBundled) {
        const MaterialSet* set = findMaterialSet(id);
        const std::shared_ptr<const MaterialSetPlanes> p = set ? materialSetPlanes(id, err) : nullptr;
        CHECK(p != nullptr);
        if (!p) continue;
        std::vector<uint8_t> rgba;
        renderMaterialSetSphere(*p, set->params, light, S, rgba);
        CHECK(rgba.size() == size_t(S) * S * 4);
        const auto px = [&](int x, int y) { return &rgba[(size_t(y) * S + x) * 4]; };
        CHECK(px(0, 0)[3] == 0 && px(S - 1, S - 1)[3] == 0 && px(S / 2, S / 2)[3] == 255);
        int partial = 0, lit = 0, inside = 0;
        for (int y = 0; y < S; ++y)
            for (int x = 0; x < S; ++x) {
                const uint8_t* q = px(x, y);
                const float r = std::hypot(x + 0.5f - S / 2.0f, y + 0.5f - S / 2.0f) / (S / 2.0f * 0.94f);
                if (q[3] > 0 && q[3] < 255) {
                    ++partial;
                    CHECK(r > 0.9f && r < 1.1f);
                }
                if (q[3] == 255) {
                    ++inside;
                    const int l = q[0] + q[1] + q[2];
                    if (l > 3 * 12 && l < 3 * 250) ++lit;
                }
            }
        CHECK(partial > 0 && inside > 0 && lit > inside * 9 / 10);
        if (dir) {
            Image img;
            img.width = img.height = S;
            img.rgba = rgba;
            CHECK(img.savePng(std::string(dir) + "/" + id + ".png", err));
        }
    }
}
