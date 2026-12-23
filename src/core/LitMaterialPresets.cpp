// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The built-in looks: presets of the LitMaterial generator, written from general knowledge of what artists need to
// see (clay, skin, wax, metals, stone, toon, reading aids ...) in our own words and numbers. No third-party images,
// no names or layouts taken from another program. The first eight keep their indices (projects and scripts name
// them); new looks are added after them. Names are plain material words.
#include "core/LitMaterial.h"

#include <algorithm>

namespace sf {

namespace {

using L = LitMaterial;
inline glm::vec3 H(unsigned hex) { return linearFromHex(hex); }

// ---- Families (the order of litMaterialFamilies) ----
constexpr const char* kClay = "Clay & sculpt";
constexpr const char* kSkin = "Skin";
constexpr const char* kWax = "Wax, gel & jade";
constexpr const char* kCeramic = "Ceramic & plastic";
constexpr const char* kMetal = "Metals";
constexpr const char* kToon = "Toon & ink";
constexpr const char* kReading = "Reading aids";
constexpr const char* kStyled = "Stylised";

// A matte clay in `hex`; `key` is how hard the light is (more = more form contrast), `warm` tints the key light.
L clayLook(const char* name, unsigned hex, float contrast, glm::vec3 keyColor = glm::vec3(1.0f), float crease = 0.5f,
           glm::vec3 shadow = glm::vec3(0.0f)) {
    L m;
    m.name = name;
    m.family = kClay;
    m.albedo = H(hex);
    m.wrap = 0.35f - 0.25f * contrast;
    m.specular = 0.05f;
    m.shininess = 9.0f;
    m.rim = glm::vec3(0.07f, 0.075f, 0.085f);
    m.rimPower = 3.2f;
    m.keyColor = keyColor;
    m.fillStrength = 0.2f - 0.1f * contrast;
    m.sky = glm::vec3(0.13f - 0.07f * contrast);
    m.ground = glm::vec3(0.07f - 0.04f * contrast);
    m.shadow = shadow;
    m.spec2 = 0.05f;
    m.shin2 = 4.0f;
    m.cavity = {crease, 0.15f};
    return m;
}

// Skin: wrapped diffuse with a red-orange subsurface bleed at the terminator; `wet` adds a sharp specular film.
L skinLook(const char* name, unsigned hex, glm::vec3 sss, float wet = 0.0f, float wrap = 0.6f) {
    L m;
    m.name = name;
    m.family = kSkin;
    m.albedo = H(hex);
    m.wrap = wrap;
    m.subsurface = sss;
    m.translucency = 0.5f;
    m.specular = 0.14f + 0.55f * wet;
    m.shininess = 26.0f + 70.0f * wet;
    m.spec2 = 0.07f + 0.1f * wet;
    m.shin2 = 6.0f;
    m.highlight = glm::vec3(1.0f, 0.84f, 0.68f);
    m.rim = sss * 0.3f + glm::vec3(0.04f);
    m.rimPower = 3.2f;
    m.cavity = {0.5f + 0.1f * wet, 0.12f};
    return m;
}

// A translucent waxy / gel body: wide wrap, glow through the thin parts, soft highlights.
L waxLook(const char* name, unsigned hex, glm::vec3 glow, float gloss = 0.45f, float translucency = 1.0f) {
    L m;
    m.name = name;
    m.family = kWax;
    m.albedo = H(hex);
    m.wrap = 0.7f;
    m.subsurface = glow * 0.6f;
    m.translucency = translucency * 0.8f;
    m.exposure = 0.82f;
    m.specular = gloss * 0.8f;
    m.shininess = 60.0f;
    m.spec2 = 0.12f;
    m.shin2 = 7.0f;
    m.rim = glow * 0.35f;
    m.rimPower = 2.6f;
    m.sky = glm::vec3(0.1f);
    m.ground = glm::vec3(0.06f);
    m.cavity = {0.38f, 0.1f};
    return m;
}

// Glossy or matte coated surfaces: plastic, enamel, glaze.
L coatLook(const char* name, unsigned hex, float gloss, float sharp, glm::vec3 rim = glm::vec3(0.08f), float crease = 0.4f) {
    L m;
    m.name = name;
    m.family = kCeramic;
    m.albedo = H(hex);
    m.wrap = 0.12f;
    m.specular = gloss;
    m.shininess = sharp;
    m.spec2 = gloss * 0.18f;
    m.shin2 = 10.0f;
    m.rim = rim;
    m.rimPower = 3.0f;
    m.cavity = {crease, 0.08f};
    return m;
}

L metalLook(const char* name, glm::vec3 f0, float rough, L::Env env = L::Env::Studio,
            glm::vec3 tint = glm::vec3(1.0f), float crease = 0.45f) {
    L m;
    m.name = name;
    m.family = kMetal;
    m.albedo = f0;
    m.metal = 1.0f;
    m.roughness = rough;
    m.env = env;
    m.metalTint = tint;
    m.shininess = 1.0f;
    m.cavity = {crease, 0.1f};
    return m;
}

L stoneLook(const char* name, unsigned hex, float rough, glm::vec3 shadow = glm::vec3(0.0f), float crease = 0.6f) {
    L m;
    m.name = name;
    m.family = kClay;
    m.albedo = H(hex);
    m.wrap = 0.18f;
    m.specular = 0.04f + (1.0f - rough) * 0.25f;
    m.shininess = 6.0f + (1.0f - rough) * 60.0f;
    m.spec2 = 0.04f;
    m.shin2 = 4.0f;
    m.shadow = shadow;
    m.sky = glm::vec3(0.14f);
    m.ground = glm::vec3(0.07f);
    m.rim = glm::vec3(0.06f);
    m.cavity = {crease, 0.22f};
    return m;
}

L toonLook(const char* name, unsigned hex, int steps, glm::vec3 shadowTint, float outline = 0.0f, float spec = 0.0f,
           glm::vec3 outlineColor = glm::vec3(0.012f)) {
    L m;
    m.name = name;
    m.family = kToon;
    m.albedo = H(hex);
    m.toonSteps = steps;
    m.toonSoftness = 0.018f;
    m.shadow = shadowTint;
    m.wrap = 0.1f;
    m.specular = spec;
    m.shininess = 260.0f;
    m.outline = outline;
    m.outlineColor = outlineColor;
    m.cavity = {0.0f, 0.0f};
    return m;
}

std::vector<L> buildPresets() {
    std::vector<L> p;
    p.reserve(112);
    // --- The first eight: indices fixed since the first Lit Spheres; parameters exactly as they were. ---
    {
        L m;
        m.name = "Sculpt"; m.family = kClay;
        m.albedo = {0.54f, 0.46f, 0.39f}; m.light = L::Light::Sculpt; m.cavity = {0.8f, 0.35f};
        p.push_back(m);
    }
    {
        L m;
        m.name = "Red Wax"; m.family = kWax;
        m.albedo = {0.50f, 0.045f, 0.03f}; m.wrap = 0.55f; m.subsurface = {0.55f, 0.06f, 0.03f};
        m.specular = 0.55f; m.shininess = 70.0f; m.rim = {0.25f, 0.08f, 0.06f};
        p.push_back(m);
    }
    {
        L m;
        m.name = "Clay"; m.family = kClay;
        m.albedo = {0.50f, 0.27f, 0.17f}; m.wrap = 0.25f; m.subsurface = {0.05f, 0.03f, 0.02f};
        m.specular = 0.06f; m.shininess = 10.0f; m.rim = {0.10f, 0.10f, 0.11f};
        p.push_back(m);
    }
    {
        L m;
        m.name = "Skin"; m.family = kSkin;
        m.albedo = {0.68f, 0.38f, 0.28f}; m.wrap = 0.6f; m.subsurface = {0.6f, 0.16f, 0.08f};
        m.specular = 0.16f; m.shininess = 28.0f; m.rim = {0.22f, 0.16f, 0.15f};
        p.push_back(m);
    }
    {
        L m;
        m.name = "Chrome"; m.family = kMetal;
        m.albedo = {0.95f, 0.96f, 1.0f}; m.shininess = 1.0f; m.metal = 1.0f; m.roughness = 0.05f;
        p.push_back(m);
    }
    {
        L m;
        m.name = "White"; m.family = kCeramic;
        m.albedo = {0.78f, 0.78f, 0.76f}; m.wrap = 0.3f; m.subsurface = {0.04f, 0.04f, 0.05f};
        m.specular = 0.3f; m.shininess = 45.0f; m.rim = {0.12f, 0.13f, 0.15f};
        p.push_back(m);
    }
    {
        L m;
        m.name = "Bronze"; m.family = kMetal;
        m.albedo = {0.80f, 0.50f, 0.25f}; m.shininess = 1.0f; m.metal = 1.0f; m.roughness = 0.35f;
        p.push_back(m);
    }
    {
        L m;
        m.name = "Soft Clay"; m.family = kClay; // the default
        m.albedo = {0.50f, 0.455f, 0.41f}; m.light = L::Light::SoftClay; m.cavity = {0.3f, 0.08f};
        p.push_back(m);
    }

    // --- Clay & sculpt greys: the working materials. Soft/hard, warm/cool, and ones that exaggerate form. ---
    p.push_back(clayLook("Grey", 0xa8a8a6, 0.8f, glm::vec3(1.0f), 0.6f));
    p.push_back(clayLook("Red Earth", 0xb5683f, 0.5f, {1.0f, 0.96f, 0.9f}));
    p.push_back(clayLook("Olive", 0x7f8a64, 0.5f));
    p.push_back(clayLook("Blue Clay", 0x6f86a6, 0.5f));
    p.push_back(clayLook("Charcoal", 0x2d2e32, 0.7f, {1.0f, 1.0f, 1.04f}, 0.5f));
    {
        // Reads every slope: a hard key, a cool fill from the other side and almost no ambient.
        L m = clayLook("Form Reader", 0x9c9a96, 1.0f, {1.0f, 0.97f, 0.92f}, 0.8f, {0.0f, 0.0f, 0.02f});
        m.note = "Hard planes, a cool fill and deep creases: made for judging form and reading stroke edges.";
        m.fillColor = {0.5f, 0.7f, 1.0f};
        m.fillStrength = 0.38f;
        m.wrap = 0.0f;
        m.diffuseExp = 3.4f;
        m.keyColor = {1.35f, 1.3f, 1.22f};
        m.cavity = {0.9f, 0.35f};
        p.push_back(m);
    }
    {
        L m = clayLook("Night", 0x6a6e78, 0.9f, {0.62f, 0.72f, 1.0f}, 0.6f);
        m.rim = {0.25f, 0.3f, 0.5f};
        m.rimPower = 2.4f;
        m.exposure = 0.85f;
        p.push_back(m);
    }

    // --- Skin, pale to deep, then wet and creature. ---
    p.push_back(skinLook("Pale Skin", 0xd8baa8, {0.62f, 0.2f, 0.14f}, 0.0f, 0.42f));
    p.push_back(skinLook("Fair Skin", 0xe2b494, {0.62f, 0.17f, 0.1f}));
    p.push_back(skinLook("Olive Skin", 0xb98a5e, {0.5f, 0.15f, 0.07f}));
    p.push_back(skinLook("Tan Skin", 0x9c6a42, {0.46f, 0.12f, 0.05f}));
    p.push_back(skinLook("Brown Skin", 0x744830, {0.36f, 0.09f, 0.04f}, 0.1f));
    p.push_back(skinLook("Deep Skin", 0x4a2c1e, {0.25f, 0.06f, 0.025f}, 0.15f));
    p.push_back(skinLook("Wet Skin", 0xd8a68c, {0.55f, 0.14f, 0.08f}, 1.0f));
    {
        L m = skinLook("Pallid", 0xb9bfae, {0.28f, 0.34f, 0.22f}, 0.1f, 0.45f);
        m.note = "A sickly grey-green skin for the undead and the unwell.";
        p.push_back(m);
    }
    p.push_back(skinLook("Lizard", 0x6f8f4e, {0.18f, 0.3f, 0.08f}, 0.25f, 0.3f));

    // --- Wax, gel and jade: light glows through the thin parts. ---
    p.push_back(waxLook("Candle", 0xf0e6cc, {0.55f, 0.38f, 0.16f}));
    p.push_back(waxLook("Honey", 0xe0a43a, {0.7f, 0.32f, 0.04f}));
    p.push_back(waxLook("Green Gel", 0x4fc47a, {0.06f, 0.6f, 0.22f}, 0.9f, 1.3f));
    p.push_back(waxLook("Amber Gel", 0xe8902a, {0.85f, 0.3f, 0.02f}, 0.9f, 1.3f));
    p.push_back(waxLook("Ice", 0xbfe0f0, {0.2f, 0.5f, 0.75f}, 1.0f, 1.0f));
    {
        L m = waxLook("Jade", 0x4c9a74, {0.05f, 0.5f, 0.28f}, 0.7f, 1.2f);
        m.wrap = 0.55f;
        m.shin2 = 12.0f;
        p.push_back(m);
    }

    // --- Ceramic, porcelain and plastic. ---
    p.push_back(coatLook("Porcelain", 0xf2f0ea, 0.7f, 140.0f, {0.1f, 0.11f, 0.13f}, 0.3f));
    p.push_back(coatLook("Blue Glaze", 0x2c58a8, 0.85f, 160.0f));
    p.push_back(coatLook("Celadon", 0x9ec3ac, 0.75f, 120.0f));
    p.push_back(coatLook("Red Gloss", 0xc4201c, 1.0f, 180.0f));
    p.push_back(coatLook("Black Gloss", 0x151518, 1.2f, 220.0f, {0.18f, 0.2f, 0.24f}, 0.3f));

    // --- Metals (F0 colours are the standard reflectance of each metal). ---
    p.push_back(metalLook("Gold", {1.0f, 0.766f, 0.336f}, 0.16f, L::Env::Warm));
    p.push_back(metalLook("Copper", {0.78f, 0.42f, 0.27f}, 0.2f, L::Env::Studio));
    p.push_back(metalLook("Old Bronze", {0.40f, 0.25f, 0.12f}, 0.3f, L::Env::Warm, glm::vec3(1.0f), 0.65f));
    p.push_back(metalLook("Gunmetal", {0.28f, 0.3f, 0.34f}, 0.22f, L::Env::Dark));
    p.push_back(metalLook("Titanium", {0.52f, 0.49f, 0.46f}, 0.3f, L::Env::Studio));
    p.push_back(metalLook("Black Chrome", {0.12f, 0.125f, 0.14f}, 0.04f, L::Env::Dark));
    p.push_back(metalLook("Satin Steel", {0.55f, 0.56f, 0.58f}, 0.4f, L::Env::Studio));
    {
        L m = metalLook("Oily Metal", {0.2f, 0.21f, 0.23f}, 0.06f, L::Env::Dark);
        m.iridescence = 0.32f;
        p.push_back(m);
    }

    // --- Stone: matte and dry, with the creases pulled dark (listed with the clays). ---
    p.push_back(stoneLook("Sandstone", 0xb9a182, 0.9f, {0.03f, 0.015f, 0.0f}));

    // --- Toon, flat and ink. ---
    p.push_back(toonLook("3-Tone Toon", 0xd8b8a0, 3, {0.35f, 0.3f, 0.45f}, 0.0f, 0.35f));
    p.push_back(toonLook("4-Tone Toon", 0xb8c8e0, 4, {0.3f, 0.34f, 0.5f}, 0.0f, 0.3f));
    p.push_back(toonLook("Ink Toon", 0xf0e6d4, 3, {0.45f, 0.4f, 0.5f}, 0.5f, 0.3f));
    p.push_back(toonLook("Skin Toon", 0xf0b898, 3, {0.55f, 0.32f, 0.35f}, 0.42f, 0.0f, {0.12f, 0.04f, 0.04f}));
    p.push_back(toonLook("Cool Toon", 0xf2eee6, 2, {0.45f, 0.5f, 0.78f}, 0.0f, 0.0f));
    {
        L m = toonLook("Ink Sketch", 0xf4f1ea, 2, {0.7f, 0.7f, 0.72f}, 0.42f, 0.0f, {0.02f, 0.02f, 0.03f});
        m.toonSoftness = 0.1f;
        p.push_back(m);
    }

    // --- Reading aids: every one is a function of the normal only, so they cost nothing extra. ---
    {
        L m;
        m.name = "Normals"; m.family = kReading;
        m.note = "The surface direction as red, green and blue, for checking where the normals point."; m.mode = L::Mode::NormalColor; m.cavity = {0.0f, 0.0f};
        p.push_back(m);
    }
    {
        L m = clayLook("Top Light", 0xd0cec8, 0.6f, glm::vec3(1.0f), 0.6f);
        m.family = kReading; m.keyDir = {0.0f, 1.0f, 0.3f}; m.sky = glm::vec3(0.06f); m.ground = glm::vec3(0.02f);
        m.fillStrength = 0.05f;
        p.push_back(m);
    }
    {
        L m = clayLook("Backlit", 0x3a3c42, 0.9f, {0.7f, 0.8f, 1.0f}, 0.4f);
        m.note = "Lit from behind: a bright rim round the model on a dark body, for checking silhouettes.";
        m.family = kReading; m.keyDir = {0.35f, 0.5f, -0.8f}; m.keyColor = {1.2f, 1.3f, 1.6f};
        m.rim = {0.55f, 0.65f, 0.95f}; m.rimPower = 1.8f; m.fillStrength = 0.08f;
        p.push_back(m);
    }
    {
        // A glass-like see-through read: dark body, bright edges where the surface turns away.
        L m;
        m.name = "Edge Glow"; m.family = kReading;
        m.note = "A cool glow that builds towards the silhouette, for reading the outline of a form.";
        m.albedo = {0.004f, 0.01f, 0.02f}; m.rim = {0.08f, 0.5f, 0.9f}; m.rimPower = 1.4f; m.fillStrength = 0.0f;
        m.sky = glm::vec3(0.1f); m.ground = glm::vec3(0.1f); m.keyColor = glm::vec3(0.0f); m.cavity = {0.0f, 0.5f};
        m.specular = 0.0f; m.rimPower = 1.15f;
        p.push_back(m);
    }

    // --- Stylised: looks that are about colour and finish rather than a real material. ---
    {
        L m = coatLook("Iridescent", 0x3a3a46, 0.8f, 100.0f, glm::vec3(0.1f), 0.35f);
        m.family = kStyled; m.iridescence = 0.6f;
        p.push_back(m);
    }
    {
        L m = coatLook("Pearl", 0xeee8e4, 0.6f, 90.0f, {0.3f, 0.28f, 0.3f}, 0.3f);
        m.family = kStyled; m.iridescence = 0.22f; m.wrap = 0.5f; m.spec2 = 0.2f; m.shin2 = 14.0f;
        p.push_back(m);
    }
    {
        L m = coatLook("Opal", 0xd8dce4, 0.7f, 80.0f, {0.2f, 0.22f, 0.3f}, 0.3f);
        m.family = kStyled; m.iridescence = 0.45f; m.wrap = 0.7f; m.subsurface = {0.2f, 0.3f, 0.45f}; m.translucency = 0.8f;
        p.push_back(m);
    }
    {
        // Velvet: dark when facing you, bright at grazing angles, no highlight.
        L m;
        m.name = "Red Velvet"; m.family = kStyled;
        m.albedo = H(0x6c0c18); m.wrap = 0.6f; m.rim = {0.75f, 0.1f, 0.14f}; m.rimPower = 1.7f; m.fillStrength = 0.1f;
        m.sky = glm::vec3(0.1f); m.ground = glm::vec3(0.05f); m.cavity = {0.5f, 0.1f};
        p.push_back(m);
    }
    {
        L m;
        m.name = "Blue Velvet"; m.family = kStyled;
        m.albedo = H(0x142060); m.wrap = 0.6f; m.rim = {0.15f, 0.28f, 0.85f}; m.rimPower = 1.7f; m.fillStrength = 0.1f;
        m.sky = glm::vec3(0.1f); m.ground = glm::vec3(0.05f); m.cavity = {0.5f, 0.1f};
        p.push_back(m);
    }
    {
        L m = clayLook("Neon Glow", 0x101018, 0.4f, glm::vec3(0.5f), 0.2f);
        m.family = kStyled; m.rim = {0.1f, 0.95f, 0.8f}; m.rimPower = 1.5f; m.subsurface = {0.0f, 0.3f, 0.3f}; m.translucency = 0.6f;
        p.push_back(m);
    }
    {
        L m;
        m.name = "Lava"; m.family = kStyled;
        m.albedo = H(0x1a1210); m.wrap = 0.5f; m.subsurface = {1.4f, 0.32f, 0.02f}; m.translucency = 1.6f;
        m.rim = {1.0f, 0.3f, 0.03f}; m.rimPower = 1.8f; m.specular = 0.1f; m.shininess = 20.0f; m.fillStrength = 0.1f;
        m.cavity = {0.6f, 0.3f};
        p.push_back(m);
    }
    return p;
}

} // namespace

const std::vector<LitMaterial>& litMaterialPresets() {
    static const std::vector<LitMaterial> presets = buildPresets();
    return presets;
}

const std::vector<std::string>& litMaterialFamilies() {
    static const std::vector<std::string> f = {kClay, kSkin, kWax, kCeramic, kMetal, kToon, kReading, kStyled};
    return f;
}

} // namespace sf
