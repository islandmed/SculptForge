// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The procedural material generator (core/LitMaterial): the preset catalogue, determinism, the parameter table,
// save / load, and a few looks that must read the way their name says.
#include "TestHarness.h"

#include "core/LitMaterial.h"
#include "core/LitSphere.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <string>

using namespace sf;

namespace {

glm::ivec3 pix(const std::vector<uint8_t>& img, int size, int i, int j) {
    const uint8_t* p = img.data() + (size_t(j) * size_t(size) + size_t(i)) * 4;
    return {p[0], p[1], p[2]};
}

} // namespace

TEST(litmaterial_catalogue) {
    const std::vector<LitMaterial>& all = litMaterialPresets();
    CHECK(all.size() >= 58 && all.size() <= 120);
    CHECK(int(all.size()) == builtinLitSphereCount());
    // The first eight keep their places: projects and scripts name them.
    const char* first[] = {"Sculpt", "Red Wax", "Clay", "Skin", "Chrome", "White", "Bronze", "Soft Clay"};
    for (int i = 0; i < 8; ++i) CHECK(std::string(litsphereName(i)) == first[i]);
    CHECK(defaultLitSphere() == 7);
    std::set<std::string> names;
    std::set<std::string> families(litMaterialFamilies().begin(), litMaterialFamilies().end());
    for (size_t i = 0; i < all.size(); ++i) {
        const std::string n = all[i].name;
        CHECK(!n.empty() && n.size() <= 28);
        CHECK(names.insert(n).second); // unique
        CHECK(families.count(all[i].family) == 1);
        CHECK(findLitSphere(n) == int(i));
        CHECK(std::string(litsphereFamily(int(i))) == all[i].family);
    }
    // Every family has looks, the ones the brief names have enough.
    for (const std::string& f : litMaterialFamilies()) {
        int n = 0;
        for (const LitMaterial& m : all) n += f == m.family ? 1 : 0;
        CHECK(n >= 4);
    }
    CHECK(std::string(litsphereFamily(-1)).empty() && std::string(litsphereFamily(100000)).empty());
}

TEST(litmaterial_deterministic_and_distinct) {
    const int size = 48;
    std::vector<std::vector<uint8_t>> img;
    for (int i = 0; i < builtinLitSphereCount(); ++i) {
        std::vector<uint8_t> a = generateLitSphere(i, size);
        CHECK(a.size() == size_t(size) * size * 4);
        CHECK(a == generateLitSphere(i, size)); // deterministic
        for (size_t k = 3; k < a.size(); k += 4) CHECK(a[k] == 255);
        img.push_back(std::move(a));
    }
    // No two looks are the same picture: mean absolute difference over the disk is at least 1.5 / 255.
    for (size_t i = 0; i < img.size(); ++i)
        for (size_t j = i + 1; j < img.size(); ++j) {
            double sum = 0.0;
            for (size_t k = 0; k < img[i].size(); ++k)
                if (k % 4 != 3) sum += std::abs(int(img[i][k]) - int(img[j][k]));
            CHECK(sum / (double(img[i].size()) * 0.75) >= 1.5);
        }
    // The preview ball for a material off the table is the same function.
    CHECK(generateLitMaterial(litMaterialPresets()[3], size) == img[3]);
}

TEST(litmaterial_looks_read_right) {
    const int size = 64;
    auto idx = [](const char* n) { return findLitSphere(n); };
    const int c = size / 2, hiI = size / 4, hiJ = size * 3 / 4, loI = size * 3 / 4, loJ = size / 4;
    // Metals are tinted: gold's red beats blue by a lot, silver stays neutral.
    const auto gold = pix(generateLitSphere(idx("Gold"), size), size, c, c * 3 / 2);
    CHECK(gold.x > gold.z + 40);
    const auto silver = pix(generateLitSphere(idx("Satin Steel"), size), size, c, c * 3 / 2);
    CHECK(std::abs(silver.x - silver.z) < 30);
    // Dark skin is darker than pale skin; wet skin has a brighter highlight than dry (compare the brightest pixel).
    auto brightest = [&](const char* n) {
        const std::vector<uint8_t> a = generateLitSphere(idx(n), size);
        int b = 0;
        for (size_t k = 0; k < a.size(); k += 4) b = std::max(b, int(a[k]) + int(a[k + 1]) + int(a[k + 2]));
        return b;
    };
    const auto pale = pix(generateLitSphere(idx("Pale Skin"), size), size, c, c);
    const auto deep = pix(generateLitSphere(idx("Deep Skin"), size), size, c, c);
    CHECK(pale.x > deep.x + 60);
    CHECK(brightest("Wet Skin") > brightest("Fair Skin") + 40);
    // Toon bands: a few flat grey levels on the lit side, never a smooth ramp.
    const std::vector<uint8_t> toon = generateLitSphere(idx("3-Tone Toon"), size);
    std::set<int> levels;
    for (int j = 0; j < size; ++j)
        for (int i = 0; i < size; ++i) {
            const float x = (i + 0.5f) / size * 2 - 1, y = (j + 0.5f) / size * 2 - 1;
            if (x * x + y * y < 0.6f) levels.insert(pix(toon, size, i, j).x / 12);
        }
    CHECK(levels.size() <= 14);
    // The key light is on the upper left for the lit looks: that side is brighter than the lower right.
    for (const char* n : {"Grey", "Candle", "Grey", "Red Gloss", "Form Reader"})
        CHECK(pix(generateLitSphere(idx(n), size), size, hiI, hiJ).x > pix(generateLitSphere(idx(n), size), size, loI, loJ).x);
    // Normal colour is the normal: facing the viewer is the (0.5, 0.5, 1) blue-ish colour, left is less red than right.
    const std::vector<uint8_t> nc = generateLitSphere(idx("Normals"), size);
    const auto mid = pix(nc, size, c, c);
    CHECK(mid.z > 200 && std::abs(mid.x - 128) < 20 && std::abs(mid.y - 128) < 20);
    CHECK(pix(nc, size, size * 3 / 4, c).x > pix(nc, size, size / 4, c).x + 60);
}

TEST(litmaterial_params_json) {
    // Every parameter has a label, a range with lo < hi and a group; get / set round trip and clamp.
    LitMaterial m = litMaterialPresets()[size_t(findLitSphere("Gold"))];
    CHECK(!litMaterialParams().empty());
    for (const LitParamInfo& p : litMaterialParams()) {
        CHECK(p.label && *p.label && p.group && *p.group && p.lo < p.hi && (p.components == 1 || p.components == 3));
        for (int k = 0; k < p.components; ++k) {
            float v = -1.0f;
            CHECK(litMaterialGet(m, p.key, k, v));
            CHECK(litMaterialSet(m, p.key, k, p.hi * 10.0f + 5.0f));
            CHECK(litMaterialGet(m, p.key, k, v) && v == p.hi); // clamped
            CHECK(litMaterialSet(m, p.key, k, p.lo - 50.0f));
            CHECK(litMaterialGet(m, p.key, k, v) && v == p.lo);
        }
    }
    float dummy = 0.0f;
    CHECK(!litMaterialGet(m, "nope", 0, dummy) && !litMaterialSet(m, "nope", 0, 1.0f));
    // JSON: a round trip keeps the picture exactly; unknown keys are ignored; garbage is an error.
    for (const LitMaterial& a : litMaterialPresets()) { // every built-in survives "save as my material" exactly
        LitMaterial b;
        std::string err;
        CHECK(litMaterialFromJson(litMaterialToJson(a), b, err));
        CHECK(generateLitMaterial(a, 32) == generateLitMaterial(b, 32));
        CHECK(b.cavity.crease == a.cavity.crease && b.toonSteps == a.toonSteps && b.env == a.env && b.mode == a.mode && b.light == a.light);
    }
    LitMaterial d;
    std::string err;
    CHECK(litMaterialFromJson("{\"metal\": 5, \"bogus\": 1, \"albedo\": [2, 0.5]}", d, err));
    CHECK(d.metal == 1.0f && d.albedo.x == 1.0f && d.albedo.y == 0.5f); // clamped, short array fills what it has
    CHECK(!litMaterialFromJson("[1,2", d, err) && !err.empty());
    CHECK(!litMaterialFromJson("[1]", d, err));
}

TEST(litmaterial_legacy_looks_unchanged) {
    // The first eight are a fixed look: a checksum of their 64 px pictures, so a generator change that moves them is
    // noticed (new looks may be added after them; these may not shift).
    uint64_t h = 1469598103934665603ull;
    for (int i = 0; i < 8; ++i)
        for (uint8_t b : generateLitSphere(i, 64)) h = (h ^ b) * 1099511628211ull;
    CHECK(h == 14064777483160799282ull);
}
