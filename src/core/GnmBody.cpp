// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/GnmBody.h"

#include "core/FaceFit.h"
#include "core/GnmHead.h"
#include "core/Multires.h"
#include "core/Project.h"
#include "core/Utf8Path.h"

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp> // glm::rotation

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <random>

// assets/gnm/gnm-body.bin.z (tools/gnm/bake_gnm_body.py), embedded by CMakeLists.txt.
namespace sf::assets {
extern const unsigned char gnmBodyData[];
extern const unsigned long long gnmBodyData_size;
} // namespace sf::assets

namespace sf {

namespace {

constexpr uint32_t kMaxBodyVertices = 0xFFFF, kMaxBodyComponents = 256, kMaxBodyJoints = 256;

float clampSlider(float v) { return std::isfinite(v) ? std::clamp(v, -kGnmBodyLimit, kGnmBodyLimit) : 0.0f; }

bool finite(const glm::vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

std::shared_ptr<const Skeleton> bodySkeleton(const GnmBodyModel& model, const std::vector<glm::vec3>& joints,
                                             uint64_t figure) {
    auto s = std::make_shared<Skeleton>();
    s->name = "Parametric Body";
    s->figure = figure;
    for (size_t j = 0; j < model.joints.size(); ++j) {
        SkelJoint out;
        out.name = model.joints[j].name;
        out.parent = model.joints[j].parent;
        out.path = out.parent < 0 ? out.name : s->joints[size_t(out.parent)].path + "/" + out.name;
        out.bind = glm::mat4(1.0f);
        out.bind[3] = glm::vec4(joints[j], 1.0f);
        const glm::vec3 local = out.parent < 0 ? joints[j] : joints[j] - joints[size_t(out.parent)];
        out.rest[3] = glm::vec4(local, 1.0f);
        s->joints.push_back(std::move(out));
    }
    s->twists = model.twists;
    s->finalize();
    return s;
}

// Gives Part `part`'s mesh (at the bind shape) its skin and puts it in `pose`.
void rigPart(Mesh& mesh, const GnmBodyModel& model, const GnmPart& part, std::shared_ptr<const Skeleton> skeleton,
             const std::vector<glm::quat>& pose) {
    auto weights = std::make_shared<SkinWeights>();
    const auto first = std::ptrdiff_t(part.firstVertex), last = first + std::ptrdiff_t(part.vertexCount);
    weights->joints.assign(model.skin.joints.begin() + first, model.skin.joints.begin() + last);
    weights->weights.assign(model.skin.weights.begin() + first, model.skin.weights.begin() + last);
    auto rig = std::make_shared<SkinRig>();
    rig->pose.assign(skeleton->joints.size(), glm::quat(1.0f, 0.0f, 0.0f, 0.0f));
    rig->skeleton = std::move(skeleton);
    rig->weights = std::move(weights);
    mesh.skin = std::move(rig);
    poseImported(mesh, pose);
}

} // namespace

bool parseGnmBody(const uint8_t* data, size_t size, GnmBodyModel& out, std::string& error) {
    const std::vector<uint8_t> raw = gnmInflate(data, size, "SFGNMB01");
    auto fail = [&](const char* what) {
        error = std::string("The parametric body data ") + what;
        return false;
    };
    if (raw.empty()) return fail("is damaged");
    GnmReader r{raw.data() + 8, raw.data() + raw.size()};
    GnmBodyModel m;
    const uint32_t nv = r.get<uint32_t>(), nq = r.get<uint32_t>(), np = r.get<uint32_t>(), nj = r.get<uint32_t>(),
                   nt = r.get<uint32_t>(), nc = r.get<uint32_t>();
    if (!r.ok || nv == 0 || nv >= kMaxBodyVertices || nq == 0 || nq >= kMaxBodyVertices || np == 0 || np > 16 ||
        nj == 0 || nj > kMaxBodyJoints || nt > kMaxBodyJoints || nj + nt > 256 || nc > kMaxBodyComponents)
        return fail("has a bad header");
    if (!readGnmParts(r, np, nv, nq, m.parts)) return fail("has bad Parts");
    // template 6, mirror 2, colour 3, head vertex 2 per vertex; quads 8, UVs 16, tile 1 per quad.
    if (!r.need(size_t(nv) * 13 + size_t(nq) * 25)) return fail("is cut short");
    m.templatePositions.resize(nv);
    for (auto& v : m.templatePositions) {
        const int16_t x = r.get<int16_t>(), y = r.get<int16_t>(), z = r.get<int16_t>();
        v = glm::vec3(x, y, z) * kGnmBodyTemplateStep;
    }
    m.quads.resize(nq);
    for (size_t q = 0; q < nq; ++q) {
        glm::uvec4& f = m.quads[q];
        for (int c = 0; c < 4; ++c) f[c] = r.get<uint16_t>();
        if (!gnmQuadInPart(m.parts, q, f)) r.ok = false;
    }
    m.quadUvs.resize(size_t(nq) * 4);
    for (auto& uv : m.quadUvs) {
        const uint16_t u = r.get<uint16_t>(), v = r.get<uint16_t>();
        uv = glm::vec2(u, v) / 65535.0f;
    }
    for (size_t q = 0; q < nq; ++q) {
        const uint8_t tile = r.get<uint8_t>();
        if (tile > 9) r.ok = false;
        for (int c = 0; c < 4; ++c) m.quadUvs[q * 4 + size_t(c)].x += float(tile);
    }
    m.mirror.resize(nv);
    for (auto& v : m.mirror) {
        v = r.get<uint16_t>();
        if (v >= nv) r.ok = false;
    }
    m.colors.resize(nv);
    for (auto& c : m.colors) {
        const uint8_t red = r.get<uint8_t>(), green = r.get<uint8_t>(), blue = r.get<uint8_t>();
        c = srgbToLinear(glm::vec3(red, green, blue) / 255.0f);
    }
    m.headVertex.resize(nv);
    for (auto& v : m.headVertex) v = r.get<uint16_t>();
    for (uint32_t j = 0; j < nj && r.ok; ++j) {
        GnmBodyJoint joint;
        joint.name = r.name();
        joint.parent = r.get<int16_t>();
        joint.position = {r.get<float>(), r.get<float>(), r.get<float>()};
        // Parents come first (a tree with one root).
        if (joint.name.empty() || !finite(joint.position) || (j == 0 ? joint.parent != -1 : joint.parent < 0 || joint.parent >= int(j)))
            r.ok = false;
        m.joints.push_back(std::move(joint));
    }
    for (uint32_t i = 0; i < nt && r.ok; ++i) {
        SkelTwist t;
        t.joint = r.get<uint16_t>();
        t.driver = r.get<uint16_t>();
        t.scale = r.get<float>();
        t.axis = {r.get<float>(), r.get<float>(), r.get<float>()};
        if (t.joint >= nj || t.driver >= nj || !std::isfinite(t.scale) || std::abs(t.scale) > 4.0f || !finite(t.axis)) r.ok = false;
        m.twists.push_back(t);
    }
    if (!r.ok || !r.need(size_t(nv) * 8)) return fail("has a bad mesh or skeleton");
    m.skin.joints.resize(nv);
    m.skin.weights.resize(nv);
    for (int k = 0; k < 4; ++k)
        for (auto& v : m.skin.joints) {
            v[k] = r.get<uint8_t>();
            if (v[k] >= nj + nt) r.ok = false;
        }
    for (int k = 0; k < 4; ++k)
        for (auto& v : m.skin.weights) v[k] = float(r.get<uint8_t>()) / 255.0f;
    for (uint32_t c = 0; c < nc && r.ok; ++c) {
        GnmBodyComponent comp;
        comp.name = r.name();
        if (!r.need(size_t(nv) * 6 + size_t(nj) * 12)) {
            r.ok = false;
            break;
        }
        comp.data.resize(size_t(nv) * 3);
        std::memcpy(comp.data.data(), r.p, size_t(nv) * 6); // (little-endian, as every platform we build for)
        r.p += size_t(nv) * 6;
        comp.joints.resize(nj);
        for (auto& j : comp.joints) {
            j = {r.get<float>(), r.get<float>(), r.get<float>()};
            if (!finite(j)) r.ok = false;
        }
        m.components.push_back(std::move(comp));
    }
    if (!r.ok || r.p != r.end) return fail("has bad sliders");
    out = std::move(m);
    return true;
}

const GnmBodyModel* gnmBodyModel(std::string* error) {
    struct Loaded {
        GnmBodyModel model;
        std::string error;
        bool ok = false;
    };
    static const Loaded loaded = [] {
        Loaded l;
        l.ok = parseGnmBody(assets::gnmBodyData, size_t(assets::gnmBodyData_size), l.model, l.error);
        return l;
    }();
    if (!loaded.ok && error) *error = loaded.error;
    return loaded.ok ? &loaded.model : nullptr;
}

void evaluateGnmBody(const GnmBodyModel& model, const GnmBodyParams& params, std::vector<glm::vec3>& positions,
                     std::vector<glm::vec3>& joints) {
    positions = model.templatePositions;
    joints.clear();
    for (const GnmBodyJoint& j : model.joints) joints.push_back(j.position);
    for (size_t c = 0; c < model.components.size() && c < params.sliders.size(); ++c) {
        const float w = clampSlider(params.sliders[c]);
        if (w == 0.0f) continue;
        const GnmBodyComponent& comp = model.components[c];
        addGnmComponent(positions, w * kGnmBodyStep, comp.data.data());
        for (size_t j = 0; j < joints.size(); ++j) joints[j] += w * comp.joints[j];
    }
    const GnmHeadModel* head = params.expression.empty() ? nullptr : gnmHeadModel();
    const GnmHeadModel::Preset* preset = head ? findGnmPreset(*head, params.expression) : nullptr;
    if (!preset) return;
    const size_t nh = head->vertexCount();
    for (size_t c = 0; c < head->expression.size() && c < preset->expression.size(); ++c) {
        const float k = std::clamp(preset->expression[c], -kGnmParamLimit, kGnmParamLimit) * head->expression[c].scale;
        const int8_t* d = head->expression[c].data.data();
        for (size_t v = 0; v < positions.size(); ++v) {
            const size_t h = model.headVertex[v];
            if (h < nh) positions[v] += k * glm::vec3(float(d[h]), float(d[nh + h]), float(d[2 * nh + h]));
        }
    }
}

bool gnmBodyPose(const Skeleton& s, const std::string& name, std::vector<glm::quat>& pose) {
    if (std::find_if(kGnmBodyPoses.begin(), kGnmBodyPoses.end(), [&](const char* p) { return name == p; }) ==
        kGnmBodyPoses.end())
        return false;
    pose.assign(s.joints.size(), glm::quat(1.0f, 0.0f, 0.0f, 0.0f));
    if (name == kGnmBodyPoses[0]) return true;
    const bool tee = name == kGnmBodyPoses[1];
    for (const char* side : {"left", "right"}) {
        const float x = side[0] == 'l' ? 1.0f : -1.0f;
        const int arm = s.find(std::string(side) + "_arm"), elbow = s.find(std::string(side) + "_elbow"),
                  hand = s.find(std::string(side) + "_hand");
        if (arm < 0 || elbow < 0 || hand < 0) continue;
        const auto at = [&](int j) { return glm::vec3(s.joints[size_t(j)].bind[3]); };
        // The upper arm and the forearm each point where the pose wants them (the binds are unturned, so these are
        // turns in the Part's space). T: straight out. Relaxed: down beside the hips, the elbow a little forward.
        const glm::vec3 upper = glm::normalize(tee ? glm::vec3(x, 0.0f, 0.0f) : glm::vec3(0.22f * x, -1.0f, -0.03f));
        const glm::vec3 lower = glm::normalize(tee ? glm::vec3(x, 0.0f, 0.0f) : glm::vec3(0.14f * x, -1.0f, 0.22f));
        const glm::quat q = glm::rotation(glm::normalize(at(elbow) - at(arm)), upper);
        pose[size_t(arm)] = q;
        const glm::vec3 forearm = glm::normalize(q * (at(hand) - at(elbow)));
        pose[size_t(elbow)] = glm::inverse(q) * glm::rotation(forearm, lower) * q;
    }
    return true;
}

GnmBodyParams randomGnmBodyParams(uint32_t seed) {
    std::mt19937 rng(seed);
    std::normal_distribution<float> normal(0.0f, 0.7f);
    GnmBodyParams p;
    p.sliders.resize(size_t(kGnmBodyPlainSliders + kGnmBodyShapeSliders + kGnmBodyFaceSliders));
    for (size_t i = 0; i < p.sliders.size(); ++i) {
        const float limit = i < size_t(kGnmBodyPlainSliders) ? 1.5f : 1.0f;
        p.sliders[i] = std::clamp(normal(rng), -limit, limit);
    }
    return p;
}

namespace {

float heightInCm(const std::vector<glm::vec3>& positions) {
    float lo = positions.empty() ? 0.0f : positions[0].y, hi = lo;
    for (const glm::vec3& p : positions) lo = std::min(lo, p.y), hi = std::max(hi, p.y);
    return hi - lo;
}

} // namespace

bool newGnmBody(Document& doc, const GnmBodyParams& params, int levels, std::string& error) {
    const GnmBodyModel* model = gnmBodyModel(&error);
    if (!model) return false;
    std::vector<glm::vec3> all, joints;
    evaluateGnmBody(*model, params, all, joints);
    std::random_device random;
    const auto skeleton = bodySkeleton(*model, joints, (uint64_t(random()) << 32) ^ random());
    std::vector<glm::quat> pose;
    if (!gnmBodyPose(*skeleton, params.pose, pose)) {
        error = "Unknown pose \"" + params.pose + "\"";
        return false;
    }
    levels = std::clamp(levels, 0, 3);
    std::vector<Mesh> meshes;
    for (const GnmPart& p : model->parts) {
        meshes.push_back(gnmPartMesh(p, all, model->quads, model->quadUvs, model->colors));
        rigPart(meshes.back(), *model, p, skeleton, pose);
        for (int l = 0; l < levels; ++l)
            if (!subdivDivide(meshes.back(), true, error)) return false;
    }
    doc.setMesh(std::move(meshes[0]), model->parts[0].name);
    for (size_t i = 1; i < meshes.size(); ++i) doc.addPart(std::move(meshes[i]), model->parts[i].name, false);
    doc.selectPart(0);
    doc.path.clear();
    doc.parametricBody.reset();
    if (isGnmBodyScene(doc)) doc.parametricBody = ParametricBody{params, gnmBodySceneHash(doc), heightInCm(all)};
    return true;
}

bool isGnmBodyScene(const Document& doc) {
    const GnmBodyModel* model = gnmBodyModel();
    if (!model || !isGnmScene(doc, model->parts)) return false;
    for (int i = 0; i < doc.partCount(); ++i)
        if (!skinFits(doc.partMesh(i))) return false;
    return true;
}

bool gnmBodySlidersLive(const Document& doc) {
    return doc.parametricBody && isGnmBodyScene(doc) && doc.parametricBody->sceneHash == gnmBodySceneHash(doc);
}

namespace {

float heightOf(const GnmBodyParams& params) {
    std::vector<glm::vec3> positions, joints;
    evaluateGnmBody(*gnmBodyModel(), params, positions, joints);
    return heightInCm(positions);
}

} // namespace

float gnmBodyHeightPerStep() {
    static const float step = [] {
        if (!gnmBodyModel()) return 1.0f;
        GnmBodyParams one;
        one.sliders = {1.0f};
        return heightOf(one) - heightOf({});
    }();
    return step;
}

void adoptGnmBody(Document& doc, GnmBodyParams params) {
    if (!isGnmBodyScene(doc)) return;
    const float height = heightOf(params);
    doc.parametricBody = ParametricBody{std::move(params), gnmBodySceneHash(doc), height};
}

bool setGnmBodyShape(Document& doc, const GnmBodyParams& params) {
    if (!gnmBodySlidersLive(doc)) return false;
    const GnmBodyModel& model = *gnmBodyModel();
    std::vector<glm::vec3> all, joints;
    evaluateGnmBody(model, params, all, joints);
    const auto skeleton = bodySkeleton(model, joints, doc.partMesh(0).skin->skeleton->figure);
    std::vector<glm::quat> pose;
    if (!gnmBodyPose(*skeleton, params.pose, pose)) return false;
    for (int i = 0; i < doc.partCount(); ++i) {
        const GnmPart& p = model.parts[size_t(i)];
        setGnmPartPositions(doc, i, p, all);
        rigPart(doc.partMesh(i), model, p, skeleton, pose);
    }
    doc.parametricBody = ParametricBody{params, gnmBodySceneHash(doc), heightInCm(all)};
    doc.modified = true;
    return true;
}

uint64_t gnmBodySceneHash(const Document& doc) {
    uint64_t h = 0;
    for (int i = 0; i < doc.partCount(); ++i) h = h * 0x100000001b3ull ^ meshShapeHash(doc.partMesh(i));
    return h;
}

bool writeGnmBodyStarterFile(const std::string& dir, std::string& error) {
    const std::filesystem::path p = pathFromUtf8(dir) / (std::string(kGnmBodyStarterId) + kProjectExtension);
    std::error_code ec;
    if (std::filesystem::exists(p, ec)) return true;
    Document d;
    if (!newGnmBody(d, {}, 0, error)) return false;
    return saveProject(pathToUtf8(p), d, error);
}

bool isGnmBodyStarterFile(const std::string& dir, const std::string& path) {
    return isGnmStarter(dir, path, kGnmBodyStarterId);
}

void registerGnmBodyCommands(CommandRegistry& registry) {
    using T = ParamSpec::Type;
    auto readParams = [](const Args& a, GnmBodyParams& p, std::string& error) {
        if (!parseGnmParamList(argString(a, "shape"), p.sliders)) {
            error = "shape is a list of numbers, e.g. \"1.2, -0.5, 0, 2\"";
            return false;
        }
        p.pose = argString(a, "pose", kGnmBodyPoses[0]);
        p.expression = argString(a, "expression");
        if (std::find_if(kGnmBodyPoses.begin(), kGnmBodyPoses.end(), [&](const char* n) { return p.pose == n; }) ==
            kGnmBodyPoses.end()) {
            error = "Unknown pose \"" + p.pose + "\"";
            return false;
        }
        if (!p.expression.empty() && std::find_if(kGnmPresetNames.begin(), kGnmPresetNames.end(), [&](const char* n) {
                return p.expression == n;
            }) == kGnmPresetNames.end()) {
            error = "Unknown expression \"" + p.expression + "\"";
            return false;
        }
        return true;
    };
    std::string shapeHelp = "Body shape: up to 36 numbers, each -2..2 (0 = average), comma-separated, in order:";
    for (const char* n : kGnmBodySliderNames) shapeHelp += std::string(" ") + n + ",";
    shapeHelp += " then 12 body shape and 12 face shape variations.";
    const std::string poseHelp = "Pose: A-Pose (default), T-Pose or Relaxed.";
    const std::string exprHelp = "A named Parametric Head expression (e.g. Smile); left out = neutral.";
    registry.add({"new_parametric_body",
                  "New scene from the Parametric Body: a human figure with hands, eyes, teeth and tongue (five Parts, all "
                  "quads with UDIM UVs, a skeleton for posing; centimetres, standing on the ground) shaped by sliders "
                  "from a statistical body model. Without levels it stays reshapeable (parametric_body_shape) until you "
                  "divide, pose or sculpt it.",
                  {{"shape", T::String, shapeHelp, false},
                   {"pose", T::String, poseHelp, false},
                   {"expression", T::String, exprHelp, false},
                   {"seed", T::Number, "A random body from this seed (overrides shape).", false},
                   {"levels", T::Number, "Subdivision levels to add (0-3; default 0: reshapeable).", false}},
                  [readParams](Document& doc, const Args& a) -> CommandResult {
                      GnmBodyParams p;
                      std::string error;
                      if (!readParams(a, p, error)) return {false, error};
                      if (a.count("seed"))
                          p.sliders = randomGnmBodyParams(uint32_t(argNumber(a, "seed", 0))).sliders;
                      if (!newGnmBody(doc, p, int(argNumber(a, "levels", 0)), error)) return {false, error};
                      size_t vertices = 0;
                      for (int i = 0; i < doc.partCount(); ++i) vertices += doc.partMesh(i).vertexCount();
                      return {true, "New Parametric Body (" + std::to_string(vertices) + " vertices, " +
                                        std::to_string(doc.partCount()) + " Parts)"};
                  }});
    registry.add({"parametric_body_shape",
                  "Reshape the Parametric Body made by new_parametric_body (before it is divided or sculpted): sets its "
                  "shape, pose and expression; parameters left out are 0 / A-Pose / neutral. Not an undo step.",
                  {{"shape", T::String, shapeHelp, false},
                   {"pose", T::String, poseHelp, false},
                   {"expression", T::String, exprHelp, false}},
                  [readParams](Document& doc, const Args& a) -> CommandResult {
                      GnmBodyParams p;
                      std::string error;
                      if (!readParams(a, p, error)) return {false, error};
                      if (!setGnmBodyShape(doc, p))
                          return {false, "The scene is not an unsculpted Parametric Body: start one with "
                                         "new_parametric_body"};
                      return {true, "Parametric Body reshaped"};
                  }});
}

} // namespace sf
