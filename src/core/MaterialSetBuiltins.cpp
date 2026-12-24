// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The bundled material sets (core/MaterialSet.h addBundledMaterialSets): assets/materials/sets/<id>/ (a set.sfmaterial
// and its PNGs, made by tools/materials/build_bundled_sets.py from CC0 sources, assets/materials/sets/SOURCES.md),
// embedded with embed_files (CMakeLists.txt).
#include "core/MaterialSet.h"

#include <cstdio>

namespace sf {

namespace assets {
extern const unsigned char matsetClayRecipe[];
extern const unsigned long long matsetClayRecipe_size;
extern const unsigned char matsetClayBaseColor[];
extern const unsigned long long matsetClayBaseColor_size;
extern const unsigned char matsetClayNormal[];
extern const unsigned long long matsetClayNormal_size;
extern const unsigned char matsetClayRoughness[];
extern const unsigned long long matsetClayRoughness_size;
extern const unsigned char matsetBronzeRecipe[];
extern const unsigned long long matsetBronzeRecipe_size;
extern const unsigned char matsetBronzeBaseColor[];
extern const unsigned long long matsetBronzeBaseColor_size;
extern const unsigned char matsetBronzeNormal[];
extern const unsigned long long matsetBronzeNormal_size;
extern const unsigned char matsetBronzeRoughness[];
extern const unsigned long long matsetBronzeRoughness_size;
extern const unsigned char matsetBronzeMetallic[];
extern const unsigned long long matsetBronzeMetallic_size;
extern const unsigned char matsetWornStoneRecipe[];
extern const unsigned long long matsetWornStoneRecipe_size;
extern const unsigned char matsetWornStoneBaseColor[];
extern const unsigned long long matsetWornStoneBaseColor_size;
extern const unsigned char matsetWornStoneNormal[];
extern const unsigned long long matsetWornStoneNormal_size;
extern const unsigned char matsetWornStoneRoughness[];
extern const unsigned long long matsetWornStoneRoughness_size;
extern const unsigned char matsetMarbleRecipe[];
extern const unsigned long long matsetMarbleRecipe_size;
extern const unsigned char matsetMarbleBaseColor[];
extern const unsigned long long matsetMarbleBaseColor_size;
extern const unsigned char matsetMarbleNormal[];
extern const unsigned long long matsetMarbleNormal_size;
extern const unsigned char matsetMarbleRoughness[];
extern const unsigned long long matsetMarbleRoughness_size;
extern const unsigned char matsetWoodRecipe[];
extern const unsigned long long matsetWoodRecipe_size;
extern const unsigned char matsetWoodBaseColor[];
extern const unsigned long long matsetWoodBaseColor_size;
extern const unsigned char matsetWoodNormal[];
extern const unsigned long long matsetWoodNormal_size;
extern const unsigned char matsetWoodRoughness[];
extern const unsigned long long matsetWoodRoughness_size;
extern const unsigned char matsetLeatherRecipe[];
extern const unsigned long long matsetLeatherRecipe_size;
extern const unsigned char matsetLeatherBaseColor[];
extern const unsigned long long matsetLeatherBaseColor_size;
extern const unsigned char matsetLeatherNormal[];
extern const unsigned long long matsetLeatherNormal_size;
extern const unsigned char matsetLeatherRoughness[];
extern const unsigned long long matsetLeatherRoughness_size;
extern const unsigned char matsetRustyMetalRecipe[];
extern const unsigned long long matsetRustyMetalRecipe_size;
extern const unsigned char matsetRustyMetalBaseColor[];
extern const unsigned long long matsetRustyMetalBaseColor_size;
extern const unsigned char matsetRustyMetalNormal[];
extern const unsigned long long matsetRustyMetalNormal_size;
extern const unsigned char matsetRustyMetalRoughness[];
extern const unsigned long long matsetRustyMetalRoughness_size;
extern const unsigned char matsetLinenRecipe[];
extern const unsigned long long matsetLinenRecipe_size;
extern const unsigned char matsetLinenBaseColor[];
extern const unsigned long long matsetLinenBaseColor_size;
extern const unsigned char matsetLinenNormal[];
extern const unsigned long long matsetLinenNormal_size;
extern const unsigned char matsetLinenRoughness[];
extern const unsigned long long matsetLinenRoughness_size;
extern const unsigned char matsetGoldRecipe[];
extern const unsigned long long matsetGoldRecipe_size;
extern const unsigned char matsetGoldBaseColor[];
extern const unsigned long long matsetGoldBaseColor_size;
extern const unsigned char matsetGoldNormal[];
extern const unsigned long long matsetGoldNormal_size;
extern const unsigned char matsetGoldRoughness[];
extern const unsigned long long matsetGoldRoughness_size;
extern const unsigned char matsetGoldMetallic[];
extern const unsigned long long matsetGoldMetallic_size;
extern const unsigned char matsetGraniteRecipe[];
extern const unsigned long long matsetGraniteRecipe_size;
extern const unsigned char matsetGraniteBaseColor[];
extern const unsigned long long matsetGraniteBaseColor_size;
extern const unsigned char matsetGraniteNormal[];
extern const unsigned long long matsetGraniteNormal_size;
extern const unsigned char matsetGraniteRoughness[];
extern const unsigned long long matsetGraniteRoughness_size;
extern const unsigned char matsetTerracottaRecipe[];
extern const unsigned long long matsetTerracottaRecipe_size;
extern const unsigned char matsetTerracottaBaseColor[];
extern const unsigned long long matsetTerracottaBaseColor_size;
extern const unsigned char matsetTerracottaNormal[];
extern const unsigned long long matsetTerracottaNormal_size;
extern const unsigned char matsetTerracottaRoughness[];
extern const unsigned long long matsetTerracottaRoughness_size;
extern const unsigned char matsetBarkRecipe[];
extern const unsigned long long matsetBarkRecipe_size;
extern const unsigned char matsetBarkBaseColor[];
extern const unsigned long long matsetBarkBaseColor_size;
extern const unsigned char matsetBarkNormal[];
extern const unsigned long long matsetBarkNormal_size;
extern const unsigned char matsetBarkRoughness[];
extern const unsigned long long matsetBarkRoughness_size;
} // namespace assets

void addBundledMaterialSets() {
    // A bundled set that doesn't load is a build mistake (tests/test_material_set_builtins.cpp loads every one); the others
    // still load.
    const auto add = [](const unsigned char* recipe, unsigned long long size, std::span<const EmbeddedFile> files, bool retired = false) {
        std::string error;
        if (!addBuiltinMaterialSet(recipe, size, files, error, retired)) std::fprintf(stderr, "bundled material set: %s\n", error.c_str());
    };
    {
        const EmbeddedFile files[] = {
            {"basecolor.png", assets::matsetClayBaseColor, assets::matsetClayBaseColor_size},
            {"normal_gl.png", assets::matsetClayNormal, assets::matsetClayNormal_size},
            {"roughness.png", assets::matsetClayRoughness, assets::matsetClayRoughness_size},
        };
        add(assets::matsetClayRecipe, assets::matsetClayRecipe_size, files);
    }
    {
        const EmbeddedFile files[] = {
            {"basecolor.png", assets::matsetBronzeBaseColor, assets::matsetBronzeBaseColor_size},
            {"normal_gl.png", assets::matsetBronzeNormal, assets::matsetBronzeNormal_size},
            {"roughness.png", assets::matsetBronzeRoughness, assets::matsetBronzeRoughness_size},
            {"metallic.png", assets::matsetBronzeMetallic, assets::matsetBronzeMetallic_size},
        };
        add(assets::matsetBronzeRecipe, assets::matsetBronzeRecipe_size, files);
    }
    {
        const EmbeddedFile files[] = {
            {"basecolor.png", assets::matsetWornStoneBaseColor, assets::matsetWornStoneBaseColor_size},
            {"normal_gl.png", assets::matsetWornStoneNormal, assets::matsetWornStoneNormal_size},
            {"roughness.png", assets::matsetWornStoneRoughness, assets::matsetWornStoneRoughness_size},
        };
        add(assets::matsetWornStoneRecipe, assets::matsetWornStoneRecipe_size, files);
    }
    {
        const EmbeddedFile files[] = {
            {"basecolor.png", assets::matsetMarbleBaseColor, assets::matsetMarbleBaseColor_size},
            {"normal_gl.png", assets::matsetMarbleNormal, assets::matsetMarbleNormal_size},
            {"roughness.png", assets::matsetMarbleRoughness, assets::matsetMarbleRoughness_size},
        };
        add(assets::matsetMarbleRecipe, assets::matsetMarbleRecipe_size, files);
    }
    {
        const EmbeddedFile files[] = {
            {"basecolor.png", assets::matsetWoodBaseColor, assets::matsetWoodBaseColor_size},
            {"normal_gl.png", assets::matsetWoodNormal, assets::matsetWoodNormal_size},
            {"roughness.png", assets::matsetWoodRoughness, assets::matsetWoodRoughness_size},
        };
        add(assets::matsetWoodRecipe, assets::matsetWoodRecipe_size, files);
    }
    {
        const EmbeddedFile files[] = {
            {"basecolor.png", assets::matsetLeatherBaseColor, assets::matsetLeatherBaseColor_size},
            {"normal_gl.png", assets::matsetLeatherNormal, assets::matsetLeatherNormal_size},
            {"roughness.png", assets::matsetLeatherRoughness, assets::matsetLeatherRoughness_size},
        };
        add(assets::matsetLeatherRecipe, assets::matsetLeatherRecipe_size, files);
    }
    {
        const EmbeddedFile files[] = {
            {"basecolor.png", assets::matsetRustyMetalBaseColor, assets::matsetRustyMetalBaseColor_size},
            {"normal_gl.png", assets::matsetRustyMetalNormal, assets::matsetRustyMetalNormal_size},
            {"roughness.png", assets::matsetRustyMetalRoughness, assets::matsetRustyMetalRoughness_size},
        };
        add(assets::matsetRustyMetalRecipe, assets::matsetRustyMetalRecipe_size, files, /*retired=*/true); // (weak at tile size; a better texture brings it back)
    }
    {
        const EmbeddedFile files[] = {
            {"basecolor.png", assets::matsetLinenBaseColor, assets::matsetLinenBaseColor_size},
            {"normal_gl.png", assets::matsetLinenNormal, assets::matsetLinenNormal_size},
            {"roughness.png", assets::matsetLinenRoughness, assets::matsetLinenRoughness_size},
        };
        add(assets::matsetLinenRecipe, assets::matsetLinenRecipe_size, files, /*retired=*/true); // (weak at tile size; a better texture brings it back)
    }
    {
        const EmbeddedFile files[] = {
            {"basecolor.png", assets::matsetGoldBaseColor, assets::matsetGoldBaseColor_size},
            {"normal_gl.png", assets::matsetGoldNormal, assets::matsetGoldNormal_size},
            {"roughness.png", assets::matsetGoldRoughness, assets::matsetGoldRoughness_size},
            {"metallic.png", assets::matsetGoldMetallic, assets::matsetGoldMetallic_size},
        };
        add(assets::matsetGoldRecipe, assets::matsetGoldRecipe_size, files);
    }
    {
        const EmbeddedFile files[] = {
            {"basecolor.png", assets::matsetGraniteBaseColor, assets::matsetGraniteBaseColor_size},
            {"normal_gl.png", assets::matsetGraniteNormal, assets::matsetGraniteNormal_size},
            {"roughness.png", assets::matsetGraniteRoughness, assets::matsetGraniteRoughness_size},
        };
        add(assets::matsetGraniteRecipe, assets::matsetGraniteRecipe_size, files, /*retired=*/true); // (weak at tile size; a better texture brings it back)
    }
    {
        const EmbeddedFile files[] = {
            {"basecolor.png", assets::matsetTerracottaBaseColor, assets::matsetTerracottaBaseColor_size},
            {"normal_gl.png", assets::matsetTerracottaNormal, assets::matsetTerracottaNormal_size},
            {"roughness.png", assets::matsetTerracottaRoughness, assets::matsetTerracottaRoughness_size},
        };
        add(assets::matsetTerracottaRecipe, assets::matsetTerracottaRecipe_size, files);
    }
    {
        const EmbeddedFile files[] = {
            {"basecolor.png", assets::matsetBarkBaseColor, assets::matsetBarkBaseColor_size},
            {"normal_gl.png", assets::matsetBarkNormal, assets::matsetBarkNormal_size},
            {"roughness.png", assets::matsetBarkRoughness, assets::matsetBarkRoughness_size},
        };
        add(assets::matsetBarkRecipe, assets::matsetBarkRecipe_size, files, /*retired=*/true); // (weak at tile size; a better texture brings it back)
    }
}

} // namespace sf
