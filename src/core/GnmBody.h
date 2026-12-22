// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Parametric Body: a human figure (with hands, eyes, teeth and tongue) to start a sculpt from, shaped with sliders
// and put in a pose before sculpting. The data is a reduced copy of Google's GNM Body v4 preview, a statistical body
// model (Apache License 2.0; docs/parametric-body.md has what is kept and changed, THIRD_PARTY_NOTICES.md the
// credit), baked by tools/gnm/bake_gnm_body.py into assets/gnm/gnm-body.bin.z and embedded in the program. No Python,
// no network: the model is linear, so the unposed shape is
//     v = template + sum(slider[i] * component[i])       (and the same for its 64 joints)
// and a pose turns those joints (core/Skeleton.h, linear blend skinning; the model's preview has no pose correctives,
// so strong bends look rough). Its expression space is the Parametric Head's, so a named expression reuses the head's
// data (core/GnmHead.h).
//
// Parts: Body, Left Eye, Right Eye, Teeth, Tongue; all quads; the model's UDIM tiles 1001-1007; a colour per vertex.
// Every Part keeps the skeleton, so the figure can be posed joint by joint afterwards (also once divided).
// Centimetres, Y up, looking down +Z, standing on Y = 0, mirror-symmetric in X at zero.
#pragma once

#include "core/GnmBodyParams.h"
#include "core/Commands.h"
#include "core/GnmShared.h"
#include "core/Skeleton.h"

#include <array>

namespace sf {

inline constexpr float kGnmBodyTemplateStep = 0.01f, kGnmBodyStep = 0.002f; // centimetres

struct GnmBodyComponent {
    std::string name;
    std::vector<int16_t> data;     // planar: x of every vertex, then y, then z, in kGnmBodyStep centimetres
    std::vector<glm::vec3> joints; // what +1 moves each joint by (cm)
};

struct GnmBodyJoint {
    std::string name;
    int parent = -1;
    glm::vec3 position{0.0f}; // template, cm
};

struct GnmBodyModel {
    std::vector<GnmPart> parts;
    std::vector<glm::vec3> templatePositions; // centimetres
    std::vector<glm::uvec4> quads;            // counter-clockwise from outside
    std::vector<glm::vec2> quadUvs;           // 4 per quad, u + its UDIM column
    std::vector<uint32_t> mirror;
    std::vector<glm::vec3> colors;    // per vertex, linear RGB
    std::vector<uint16_t> headVertex; // the Parametric Head vertex whose expression it takes (0xFFFF none)
    std::vector<GnmBodyJoint> joints;
    std::vector<SkelTwist> twists; // the model's twist helpers (hidden; core/Skeleton.h)
    SkinWeights skin;              // per vertex, of the whole model
    std::vector<GnmBodyComponent> components;
    size_t vertexCount() const { return templatePositions.size(); }
};

// The sliders, in the baked order (a test checks they agree). The first kGnmBodyMainSliders are always shown, the
// next up to kGnmBodyPlainSliders are behind "More sliders"; after them come the body and face shape variations.
inline constexpr std::array<const char*, 12> kGnmBodySliderNames = {
    "Height",     "Build",      "Shoulders",  "Hips",        "Limb Length", "Head Size",
    "Hands",      "Waist",      "Arm Length", "Leg Length",  "Neck Length", "Feet"};
inline constexpr int kGnmBodyMainSliders = 7;
inline constexpr int kGnmBodyPlainSliders = int(kGnmBodySliderNames.size());
inline constexpr int kGnmBodyShapeSliders = 12, kGnmBodyFaceSliders = 12;
inline constexpr float kGnmBodyLimit = 2.0f; // two standard deviations either way
// The pose presets; the first is the model's own (unposed) A-pose.
inline constexpr std::array<const char*, 3> kGnmBodyPoses = {"A-Pose", "T-Pose", "Relaxed"};


bool parseGnmBody(const uint8_t* data, size_t size, GnmBodyModel& out, std::string& error);
// The embedded model, parsed once (thread-safe); null with `error` if it is damaged.
const GnmBodyModel* gnmBodyModel(std::string* error = nullptr);
// The unposed shape at `params` (cm, the model's vertex order) and its joints.
void evaluateGnmBody(const GnmBodyModel& model, const GnmBodyParams& params, std::vector<glm::vec3>& positions,
                     std::vector<glm::vec3>& joints);
// The joints' turns for the pose preset `name` on `skeleton` (a body's); false for an unknown name.
bool gnmBodyPose(const Skeleton& skeleton, const std::string& name, std::vector<glm::quat>& pose);
// A random body (no expression, the pose kept by the caller). The same seed gives the same body.
GnmBodyParams randomGnmBodyParams(uint32_t seed);

// Replaces the scene with the body at `params`, divided `levels` times (0-3). Clears the history and the path, like a
// starter mesh. On failure `doc` is untouched.
bool newGnmBody(Document& doc, const GnmBodyParams& params, int levels, std::string& error);
// Whether the scene is still the body newGnmBody made with no levels (Parts by name and vertex count, no sculpt
// layers, no subdivision levels), so the sliders can reshape it.
bool isGnmBodyScene(const Document& doc);
// Whether the sliders still own the figure: a body nothing has sculpted or posed since they shaped it.
bool gnmBodySlidersLive(const Document& doc);
// How many centimetres taller one step of the Height slider makes the figure.
float gnmBodyHeightPerStep();
// A saved project's sliders, taken up by the loaded scene (core/Project.cpp). Ignored if the scene is not a body.
void adoptGnmBody(Document& doc, GnmBodyParams params);
// Reshapes and reposes that body in place (no undo step, like the head). False unless the sliders are live.
bool setGnmBodyShape(Document& doc, const GnmBodyParams& params);
// Changes when any of the body's Parts changes shape (a stroke, a joint turned): the sliders would overwrite that.
uint64_t gnmBodySceneHash(const Document& doc);

inline constexpr const char* kGnmBodyStarterId = "parametric-body";
bool writeGnmBodyStarterFile(const std::string& dir, std::string& error);
bool isGnmBodyStarterFile(const std::string& dir, const std::string& path);

// new_parametric_body, parametric_body_shape (called by the CommandRegistry constructor).
void registerGnmBodyCommands(CommandRegistry& registry);

} // namespace sf
