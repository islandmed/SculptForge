// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Parametric Head: a human head to start a sculpt from, shaped with sliders before sculpting. The data is a reduced
// copy of Google's GNM Head v4 statistical head model (Apache License 2.0; docs/parametric-head.md has what is kept
// and changed, THIRD_PARTY_NOTICES.md the credit), baked by tools/gnm/bake_gnm_head.py into assets/gnm/gnm-head.bin.z
// and embedded in the program. No Python, no network: the model is linear, so a shape is
//     v = template + sum(identity[i] * identityBasis[i]) + sum(expression[j] * expressionBasis[j])
// (GNM's own bind-pose maths; its joints and pose correctives do nothing at rest and are not kept).
//
// Kept: the skin ("Head"), both eyes, the teeth with their gums and the tongue as Parts, all quads with UVs and a
// colour per vertex (eye white, iris, pupil, teeth, gums, tongue, inside of the mouth); 40 face-shape and 16 mouth
// components (the mirror-symmetric principal variation of GNM's identity and lower-face components, unit variance)
// and 8 components per eye, int8 with a scale each. Centimetres, Y up, looking down +Z, standing on Y = 0, exactly
// mirror-symmetric in X at zero (every shape and mouth slider keeps it so).
#pragma once

#include "core/Commands.h"
#include "core/Document.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace sf {

struct GnmHeadPart {
    std::string name;
    uint32_t firstVertex = 0, vertexCount = 0, firstQuad = 0, quadCount = 0;
};

struct GnmHeadComponent {
    std::string name;      // GNM's own ("head_000", "lower_face_region_003", "left_eye_region_001")
    float scale = 1.0f;    // centimetres per int8 step
    std::vector<int8_t> data; // planar: x of every vertex, then y, then z
};

struct GnmHeadModel {
    std::vector<GnmHeadPart> parts;
    std::vector<glm::vec3> templatePositions; // centimetres
    std::vector<glm::uvec4> quads;            // counter-clockwise from outside
    std::vector<glm::vec2> quadUvs;           // 4 per quad
    std::vector<uint32_t> mirror;             // each vertex's mirror image across X = 0
    std::vector<glm::vec3> colors;            // per vertex, linear RGB
    std::vector<GnmHeadComponent> identity;   // face shape
    std::vector<GnmHeadComponent> expression; // 0..15 mouth and jaw, 16..23 left eye, 24..31 right eye
    // From GNM's semantic sampler, decoded by the baker (the program runs no network): named expressions (each a
    // full set of expression parameters), the masculine-feminine direction (identity parameters per +1), the four
    // ancestry offsets (each group's average face less the even mix's) and random faces (each a feminine value, an
    // ancestry mix and the identity parameters that go with them).
    struct Preset {
        std::string name; // English, shown through tr()
        std::vector<float> expression;
    };
    struct Face {
        float feminine = 0.0f;
        std::vector<float> ancestry; // weights, summing to 1
        std::vector<float> identity;
    };
    struct Ancestry {
        std::string name; // English, shown through tr()
        std::vector<float> offset;
    };
    std::vector<Preset> presets;
    std::vector<float> feminine;
    std::vector<Ancestry> ancestry;
    std::vector<Face> faces;
    size_t vertexCount() const { return templatePositions.size(); }
};

// Slider groups of the expression components (indices into GnmHeadModel::expression).
inline constexpr int kGnmMouthFirst = 0, kGnmMouthCount = 16;
inline constexpr int kGnmLeftEyeFirst = 16, kGnmRightEyeFirst = 24, kGnmEyeCount = 8;
// The sliders' range: the parameters are unit-variance, and two standard deviations either way still looks like a
// person (checked at both ends of every slider); further out, faces and mouths stop looking natural.
inline constexpr float kGnmParamLimit = 2.0f;
// Random Face: a mild face (each parameter normal * spread, kept inside +-1).
inline constexpr float kGnmRandomLimit = 1.0f;

// Parses a baked file (zlib-compressed, as the baker writes it). False with `error` on anything malformed.
bool parseGnmHead(const uint8_t* data, size_t size, GnmHeadModel& out, std::string& error);
// The embedded model, parsed once (thread-safe); null with `error` if it is damaged.
const GnmHeadModel* gnmHeadModel(std::string* error = nullptr);

// The shape's parameters: missing entries are 0, extra ones ignored, each clamped to +-kGnmParamLimit.
struct GnmHeadParams {
    std::vector<float> identity;
    std::vector<float> expression;
    float feminine = 0.0f; // -1 the average masculine face's shape .. +1 the average feminine one's (added to identity);
                           // out to +-2 it goes as far again (exaggerated)
    // Ancestry mix: a weight 0..1 per GnmHeadModel::ancestry group, normalised (only the proportions count; empty or
    // all 0 = an even mix, the average head).
    std::vector<float> ancestry;
    // Strength (character): how far the face is from the average head, as a multiple of all the above (1 = as set,
    // 0 = the average head, up to 3 = a caricature). Expression is not scaled.
    float strength = 1.0f;
};
inline constexpr float kGnmStrengthLimit = 3.0f;
inline constexpr float kGnmRandomStrength = 1.5f; // Random Face's strength: visibly different people
inline constexpr float kGnmFeminineLimit = 2.0f;
// The named expressions the baker writes, in order (GnmHeadModel::presets; a test checks they agree). Kept here so
// the commands' help needs no model loaded.
inline constexpr std::array<const char*, 16> kGnmPresetNames = {
    "Smile", "Wide Smile", "Frown", "Surprise", "Disgust", "Snarl", "Squint", "Scrunch", "Wide Mouth", "Pucker", "Oh",
    "Puff Cheeks", "Cheeks In", "Lips In", "Wink Left", "Wink Right"};
// The ancestry groups, in order (GnmHeadModel::ancestry): the four groups GNM's head model was trained with.
inline constexpr std::array<const char*, 4> kGnmAncestryNames = {"African", "Asian", "European", "Middle Eastern"};
inline constexpr float kGnmAncestryDefault = 0.5f; // each slider's start (an even mix)
// Every vertex of the model at `params` (centimetres, the model's vertex order: Part after Part).
void evaluateGnmHead(const GnmHeadModel& model, const GnmHeadParams& params, std::vector<glm::vec3>& out);
// A random face: one of the model's pre-decoded random faces (varied in the masculine-feminine weight and the rest),
// each shape parameter kept inside +-kGnmRandomLimit, at strength kGnmRandomStrength; no expression. The same seed
// gives the same face.
GnmHeadParams randomGnmHeadParams(const GnmHeadModel& model, uint32_t seed);
// The ancestry mix the sliders give: weights summing to 1, one per GnmHeadModel::ancestry group (an even mix when the
// sliders are empty or all 0).
std::vector<float> gnmAncestryMix(const GnmHeadModel& model, const std::vector<float>& sliders);
// The named expression (GnmHeadModel::presets), or null.
const GnmHeadModel::Preset* findGnmPreset(const GnmHeadModel& model, const std::string& name);

// Replaces the scene with the head at `params` (Parts Head, Left Eye, Right Eye, Teeth, Tongue; the Head active),
// divided `levels` times (0-4). Every Part is closed (the baker caps the bust cut and the backs of the eyes, teeth
// and tongue with quads that follow the sliders). Clears the history and the path, like a starter mesh. On failure `doc` is untouched.
bool newGnmHead(Document& doc, const GnmHeadParams& params, int levels, std::string& error);
// Whether the scene is still the head newGnmHead made with no levels (Parts by name and vertex count, no sculpt
// layers, no subdivision levels), so the sliders can reshape it.
bool isGnmHeadScene(const Document& doc);
// Reshapes that head in place (positions and normals; no undo step, like live face weights). False if the scene
// is not one (isGnmHeadScene).
bool setGnmHeadShape(Document& doc, const GnmHeadParams& params);
// "0.5, -1, 2" -> {0.5, -1, 2} (commas or spaces; empty = none). False on anything that isn't a number.
bool parseGnmParamList(const std::string& text, std::vector<float>& out);

// The Library's tile for it (Library > Tool > Starter meshes): `dir`/parametric-head.sfproj, the head at zero, written
// once (left alone when it is there, so its thumbnail stays cached). Opening it runs New Parametric Head.
inline constexpr const char* kGnmHeadStarterId = "parametric-head";
bool writeGnmHeadStarterFile(const std::string& dir, std::string& error);
bool isGnmHeadStarterFile(const std::string& dir, const std::string& path);

// new_parametric_head, parametric_head_shape (called by the CommandRegistry constructor).
void registerGnmHeadCommands(CommandRegistry& registry);

} // namespace sf
