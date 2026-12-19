// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Lighting presets (core/LightingPreset.h): the built-in Studio clay, the keys' round trip through JSON and a file, clamping
// and refusing bad words, one shadow-casting light, name handling, and that Studio clay is the setup it was made from.
#include "TestHarness.h"

#include "core/LightingPreset.h"

using namespace sf;

TEST(lighting_studio_clay_is_there_and_matches_its_source) {
    const LightingPreset* p = findBuiltinLightingPreset("studio CLAY");
    CHECK(p != nullptr);
    if (!p) return;
    CHECK(p->builtin && p->pbr);
    CHECK(p->environment == "photo_studio" && p->rotation == 180.0f && p->exposure == -0.3f && p->toneMap == ToneMap::Aces);
    CHECK(p->roughness == 0.49f && p->metallic == 0.03f && p->cavity == 0.42f);
    CHECK(p->shadows == 1 && p->shadowStrength == 2.0f && p->shadowSoftness == 0.46f);
    CHECK(p->ao == 1 && p->aoStrength == 1.0f && p->aoSoftness == 0.0f && p->occlusionInLitSphere);
    CHECK(p->lightIntensity == 0.48f && p->lightAmbient == 0.0f);
    CHECK(p->lights.size() == 3);
    if (p->lights.size() != 3) return;
    CHECK(p->lights[0].role == "key" && p->lights[0].shadows && p->lights[0].intensity == 0.45f);
    CHECK(p->lights[1].role == "rim" && !p->lights[1].shadows && p->lights[1].intensity == 2.16f && p->lights[1].color[2] > p->lights[1].color[0]);
    CHECK(p->lights[2].role == "fill" && !p->lights[2].shadows && p->lights[2].intensity == 0.06f);
    // Ours name no one else's product or file.
    CHECK(p->environment == "studio" || p->environment == "photo_studio" || p->environment == "small_studio" || p->environment == "outdoor_sky");
    CHECK(findBuiltinLightingPreset("nothing") == nullptr);
}

TEST(lighting_preset_round_trips_through_json_text) {
    LightingPreset p = *findBuiltinLightingPreset("Studio clay");
    p.name = "Mine";
    p.builtin = false;
    p.litsphere = "Soft Clay";
    p.lightYaw = -20.0f;
    p.lightPitch = 12.5f;
    const std::string text = lightingPresetsToText({p});
    std::vector<LightingPreset> back;
    std::string err;
    CHECK(lightingPresetsFromText(text, back, err));
    CHECK(back.size() == 1);
    if (back.empty()) return;
    CHECK(back[0].name == "Mine" && !back[0].builtin);
    CHECK(back[0].sameLook(p));
    CHECK(back[0].litsphere == "Soft Clay");
}

TEST(lighting_preset_values_are_clamped_and_words_checked) {
    Json j;
    std::string err;
    CHECK(Json::parse(R"({"name":"X","exposure":99,"roughness":-4,"shadow_strength":9,"lights":[{"role":"KEY","intensity":50,"yaw":400}]})", j, err));
    LightingPreset p;
    CHECK(lightingPresetFromJson(j, LightingPreset{}, p, err));
    CHECK(p.exposure == 6.0f && p.roughness == 0.0f && p.shadowStrength == 2.0f);
    CHECK(p.lights.size() == 1 && p.lights[0].role == "key" && p.lights[0].intensity == 3.0f && p.lights[0].yaw == 180.0f);
    Json bad;
    CHECK(Json::parse(R"({"shading":"matte"})", bad, err));
    CHECK(!lightingPresetFromJson(bad, LightingPreset{}, p, err) && !err.empty());
    CHECK(Json::parse(R"({"lights":[{"role":"spot"}]})", bad, err));
    CHECK(!lightingPresetFromJson(bad, LightingPreset{}, p, err));
    CHECK(Json::parse(R"({"shadows":"sometimes"})", bad, err));
    CHECK(!lightingPresetFromJson(bad, LightingPreset{}, p, err));
    CHECK(Json::parse("[1,2]", bad, err));
    CHECK(!lightingPresetFromJson(bad, LightingPreset{}, p, err));
}

TEST(lighting_missing_keys_keep_the_base_and_one_light_casts_shadows) {
    LightingPreset base = *findBuiltinLightingPreset("Studio clay");
    Json j;
    std::string err;
    CHECK(Json::parse(R"({"exposure":1.5,"lights":[{"role":"key","shadows":true},{"role":"fill","shadows":true}]})", j, err));
    LightingPreset p;
    CHECK(lightingPresetFromJson(j, base, p, err));
    CHECK(p.exposure == 1.5f && p.rotation == base.rotation && p.roughness == base.roughness && p.shadows == 1);
    CHECK(p.lights.size() == 2 && p.lights[0].shadows && !p.lights[1].shadows);
    // More than four lights: the first four.
    CHECK(Json::parse(R"({"lights":[{},{},{},{},{},{}]})", j, err));
    CHECK(lightingPresetFromJson(j, base, p, err) && p.lights.size() == size_t(kMaxPresetLights));
}

TEST(lighting_file_accepts_a_single_preset_and_refuses_junk) {
    std::vector<LightingPreset> got;
    std::string err;
    CHECK(lightingPresetsFromText(R"({"name":"Solo","shading":"pbr","exposure":0.5})", got, err));
    CHECK(got.size() == 1 && got[0].name == "Solo" && got[0].pbr && got[0].exposure == 0.5f);
    CHECK(!lightingPresetsFromText("not json", got, err));
    CHECK(!lightingPresetsFromText(R"({"hello":1})", got, err));
    CHECK(!lightingPresetsFromText(R"({"presets":[]})", got, err));
    CHECK(!lightingPresetsFromText(R"({"presets":[{"name":"a","tone_map":"sepia"}]})", got, err));
    CHECK(!lightingPresetsFromText(std::string(2u << 20, ' '), got, err));
    // A name from a file can't claim to be ours.
    CHECK(lightingPresetsFromText(R"({"presets":[{"name":"Studio clay"}]})", got, err) && !got[0].builtin);
}

TEST(lighting_same_look_ignores_the_name_and_sees_changes) {
    const LightingPreset a = *findBuiltinLightingPreset("Studio clay");
    LightingPreset b = a;
    b.name = "Other";
    b.builtin = false;
    CHECK(a.sameLook(b));
    b.exposure += 0.2f;
    CHECK(!a.sameLook(b));
    b = a;
    b.lights[1].color[0] += 0.1f;
    CHECK(!a.sameLook(b));
    b = a;
    b.lights.pop_back();
    CHECK(!a.sameLook(b));
}

TEST(lighting_unique_names) {
    const std::vector<std::string> names = {"Studio clay", "My lighting", "my lighting 2"};
    CHECK(uniqueLightingPresetName("Fresh", names) == "Fresh");
    CHECK(uniqueLightingPresetName("My Lighting", names) == "My Lighting 3");
    CHECK(uniqueLightingPresetName("", names) == "My lighting 3");
    CHECK(uniqueLightingPresetName("Studio clay", names) == "Studio clay 2");
}
