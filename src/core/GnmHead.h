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
// Kept: the skin ("Head") and both eyes ("Left Eye", "Right Eye") as Parts, all quads with UVs; 40 face-shape
// (identity) components and 32 expression components (16 mouth and jaw, 8 per eye), int8 with a scale each.
// Centimetres, Y up, looking down +Z, standing on Y = 0, exactly mirror-symmetric in X at zero.
#pragma once

#include "core/Commands.h"
#include "core/Document.h"

#include <glm/glm.hpp>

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
    std::vector<GnmHeadComponent> identity;   // face shape
    std::vector<GnmHeadComponent> expression; // 0..15 mouth and jaw, 16..23 left eye, 24..31 right eye
    size_t vertexCount() const { return templatePositions.size(); }
};

// Slider groups of the expression components (indices into GnmHeadModel::expression).
inline constexpr int kGnmMouthFirst = 0, kGnmMouthCount = 16;
inline constexpr int kGnmLeftEyeFirst = 16, kGnmRightEyeFirst = 24, kGnmEyeCount = 8;
// The parameters' useful range (GNM's are unit-variance: about -3..3).
inline constexpr float kGnmParamLimit = 3.0f;

// Parses a baked file (zlib-compressed, as the baker writes it). False with `error` on anything malformed.
bool parseGnmHead(const uint8_t* data, size_t size, GnmHeadModel& out, std::string& error);
// The embedded model, parsed once (thread-safe); null with `error` if it is damaged.
const GnmHeadModel* gnmHeadModel(std::string* error = nullptr);

// The shape's parameters: missing entries are 0, extra ones ignored, each clamped to +-kGnmParamLimit.
struct GnmHeadParams {
    std::vector<float> identity;
    std::vector<float> expression;
};
// Every vertex of the model at `params` (centimetres, the model's vertex order: Part after Part).
void evaluateGnmHead(const GnmHeadModel& model, const GnmHeadParams& params, std::vector<glm::vec3>& out);
// A random face (the first 40 face-shape parameters from a normal distribution scaled by `spread`, 0..1; no
// expression): the same seed gives the same face.
GnmHeadParams randomGnmHeadParams(const GnmHeadModel& model, uint32_t seed, float spread = 0.8f);

// Replaces the scene with the head at `params` (Parts Head, Left Eye, Right Eye; the Head active), divided `levels`
// times (0-4). Clears the history and the path, like a starter mesh. On failure `doc` is untouched.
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
