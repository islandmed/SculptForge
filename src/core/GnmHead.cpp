// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Skeleton.h"
#include "core/GnmHead.h"

#include "core/FaceFit.h"

#include "core/Multires.h"
#include "core/Project.h"
#include "core/Utf8Path.h"

#include <stb_image.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <random>

// assets/gnm/gnm-head.bin.z (tools/gnm/bake_gnm_head.py), embedded by CMakeLists.txt.
namespace sf::assets {
extern const unsigned char gnmHeadData[];
extern const unsigned long long gnmHeadData_size;
} // namespace sf::assets

namespace sf {

namespace {

struct Reader {
    const uint8_t* p;
    const uint8_t* end;
    bool ok = true;
    bool need(size_t n) {
        if (!ok || size_t(end - p) < n) ok = false;
        return ok;
    }
    template <class T> T get() {
        T v{};
        if (!need(sizeof(T))) return v;
        std::memcpy(&v, p, sizeof(T)); // the file is little-endian, as every platform we build for
        p += sizeof(T);
        return v;
    }
    std::string name() {
        const uint8_t n = get<uint8_t>();
        if (!need(n)) return {};
        std::string s(reinterpret_cast<const char*>(p), n);
        p += n;
        return s;
    }
};

constexpr uint32_t kMaxVertices = 1u << 20, kMaxComponents = 1024;

float clampParam(float v) { return std::isfinite(v) ? std::clamp(v, -kGnmParamLimit, kGnmParamLimit) : 0.0f; }

void addComponents(std::vector<glm::vec3>& out, const std::vector<GnmHeadComponent>& comps,
                   const std::vector<float>& weights, bool clamp = true) {
    const size_t nv = out.size();
    for (size_t c = 0; c < comps.size() && c < weights.size(); ++c) {
        const float w = clamp ? clampParam(weights[c]) : (std::isfinite(weights[c]) ? weights[c] : 0.0f);
        if (w == 0.0f) continue;
        const float k = w * comps[c].scale;
        const int8_t* x = comps[c].data.data();
        const int8_t* y = x + nv;
        const int8_t* z = y + nv;
        for (size_t v = 0; v < nv; ++v) out[v] += k * glm::vec3(float(x[v]), float(y[v]), float(z[v]));
    }
}

// The Part `part` of the model at `all` (the model's positions) as a quad mesh with UVs.
Mesh partMesh(const GnmHeadModel& model, const GnmHeadPart& part, const std::vector<glm::vec3>& all) {
    Mesh m;
    m.positions.assign(all.begin() + part.firstVertex, all.begin() + part.firstVertex + part.vertexCount);
    m.triangles.reserve(size_t(part.quadCount) * 2);
    m.uvs.reserve(size_t(part.quadCount) * 6);
    for (uint32_t q = part.firstQuad; q < part.firstQuad + part.quadCount; ++q) {
        const glm::uvec4 f = model.quads[q] - glm::uvec4(part.firstVertex);
        const glm::vec2* uv = &model.quadUvs[size_t(q) * 4];
        const uint32_t t = uint32_t(m.triangles.size());
        m.triangles.push_back({f.x, f.y, f.z}); // (a,b,c) + (a,c,d), paired as one quad (as OBJ import does)
        m.triangles.push_back({f.x, f.z, f.w});
        m.uvs.insert(m.uvs.end(), {uv[0], uv[1], uv[2], uv[0], uv[2], uv[3]});
        m.pairQuad(t, t + 1);
    }
    m.colors.assign(model.colors.begin() + part.firstVertex, model.colors.begin() + part.firstVertex + part.vertexCount);
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

} // namespace

bool parseGnmHead(const uint8_t* data, size_t size, GnmHeadModel& out, std::string& error) {
    int len = 0;
    std::unique_ptr<char, decltype(&std::free)> raw(
        size > 0 && size < (1u << 30) ? stbi_zlib_decode_malloc(reinterpret_cast<const char*>(data), int(size), &len)
                                      : nullptr,
        &std::free);
    if (!raw || len <= 8 || std::memcmp(raw.get(), "SFGNMH02", 8) != 0) {
        error = "The parametric head data is damaged";
        return false;
    }
    Reader r{reinterpret_cast<const uint8_t*>(raw.get()) + 8, reinterpret_cast<const uint8_t*>(raw.get()) + len};
    GnmHeadModel m;
    const uint32_t nv = r.get<uint32_t>(), nq = r.get<uint32_t>(), np = r.get<uint32_t>();
    if (!r.ok || nv == 0 || nv > kMaxVertices || nq == 0 || nq > kMaxVertices || np == 0 || np > 16) {
        error = "The parametric head data has a bad header";
        return false;
    }
    uint32_t nextVertex = 0, nextQuad = 0;
    for (uint32_t i = 0; i < np && r.ok; ++i) {
        GnmHeadPart p;
        p.name = r.name();
        p.firstVertex = r.get<uint32_t>();
        p.vertexCount = r.get<uint32_t>();
        p.firstQuad = r.get<uint32_t>();
        p.quadCount = r.get<uint32_t>();
        // Parts are consecutive runs of vertices and quads that cover the model.
        if (p.firstVertex != nextVertex || p.firstQuad != nextQuad || p.vertexCount == 0 || p.quadCount == 0 ||
            p.vertexCount > nv - p.firstVertex || p.quadCount > nq - p.firstQuad)
            r.ok = false;
        nextVertex += p.vertexCount;
        nextQuad += p.quadCount;
        m.parts.push_back(std::move(p));
    }
    if (!r.ok || nextVertex != nv || nextQuad != nq) {
        error = "The parametric head data has bad Parts";
        return false;
    }
    if (!r.need(size_t(nv) * 12 + size_t(nq) * 16 + size_t(nq) * 32 + size_t(nv) * 4 + size_t(nv) * 3)) {
        error = "The parametric head data is cut short";
        return false;
    }
    m.templatePositions.resize(nv);
    for (auto& v : m.templatePositions) v = {r.get<float>(), r.get<float>(), r.get<float>()};
    m.quads.resize(nq);
    for (size_t q = 0; q < nq; ++q) {
        glm::uvec4& f = m.quads[q];
        f = {r.get<uint32_t>(), r.get<uint32_t>(), r.get<uint32_t>(), r.get<uint32_t>()};
        // Each quad stays inside its own Part.
        const auto part = std::find_if(m.parts.begin(), m.parts.end(), [&](const GnmHeadPart& p) {
            return q >= p.firstQuad && q < p.firstQuad + p.quadCount;
        });
        for (int c = 0; c < 4; ++c)
            if (f[c] < part->firstVertex || f[c] >= part->firstVertex + part->vertexCount) r.ok = false;
    }
    m.quadUvs.resize(size_t(nq) * 4);
    for (auto& uv : m.quadUvs) {
        uv = {r.get<float>(), r.get<float>()};
        if (!std::isfinite(uv.x) || !std::isfinite(uv.y)) r.ok = false;
    }
    m.mirror.resize(nv);
    for (auto& v : m.mirror) {
        v = r.get<uint32_t>();
        if (v >= nv) r.ok = false;
    }
    m.colors.resize(nv);
    for (auto& c : m.colors) {
        const uint8_t rgb[3] = {r.get<uint8_t>(), r.get<uint8_t>(), r.get<uint8_t>()};
        c = srgbToLinear(glm::vec3(rgb[0], rgb[1], rgb[2]) / 255.0f);
    }
    for (const auto& v : m.templatePositions)
        if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z)) r.ok = false;
    const uint32_t ni = r.get<uint32_t>(), ne = r.get<uint32_t>();
    if (!r.ok || ni > kMaxComponents || ne > kMaxComponents) {
        error = "The parametric head data has bad faces or components";
        return false;
    }
    for (uint32_t c = 0; c < ni + ne && r.ok; ++c) {
        GnmHeadComponent comp;
        comp.name = r.name();
        comp.scale = r.get<float>();
        if (!std::isfinite(comp.scale) || comp.scale < 0.0f || !r.need(size_t(nv) * 3)) {
            r.ok = false;
            break;
        }
        comp.data.assign(reinterpret_cast<const int8_t*>(r.p), reinterpret_cast<const int8_t*>(r.p) + size_t(nv) * 3);
        r.p += size_t(nv) * 3;
        (c < ni ? m.identity : m.expression).push_back(std::move(comp));
    }
    // The sampler's outputs.
    auto floats = [&](size_t n, std::vector<float>& v) {
        if (!r.need(n * 4)) {
            r.ok = false;
            return;
        }
        v.resize(n);
        for (float& x : v) {
            x = r.get<float>();
            if (!std::isfinite(x) || std::abs(x) > 100.0f) r.ok = false;
        }
    };
    const uint32_t npre = r.get<uint32_t>();
    if (npre > 256) r.ok = false;
    for (uint32_t i = 0; i < npre && r.ok; ++i) {
        GnmHeadModel::Preset p;
        p.name = r.name();
        floats(ne, p.expression);
        if (p.name.empty()) r.ok = false;
        m.presets.push_back(std::move(p));
    }
    floats(ni, m.feminine);
    const uint32_t na = r.get<uint32_t>();
    if (na > 16) r.ok = false;
    for (uint32_t i = 0; i < na && r.ok; ++i) {
        GnmHeadModel::Ancestry g;
        g.name = r.name();
        floats(ni, g.offset);
        if (g.name.empty()) r.ok = false;
        m.ancestry.push_back(std::move(g));
    }
    const uint32_t nf = r.get<uint32_t>();
    if (nf > 65536) r.ok = false;
    for (uint32_t i = 0; i < nf && r.ok; ++i) {
        GnmHeadModel::Face f;
        std::vector<float> one;
        floats(1, one);
        f.feminine = one.empty() ? 0.0f : one[0];
        floats(na, f.ancestry);
        floats(ni, f.identity);
        m.faces.push_back(std::move(f));
    }
    if (!r.ok || r.p != r.end) {
        error = "The parametric head data has bad components";
        return false;
    }
    out = std::move(m);
    return true;
}

const GnmHeadModel* gnmHeadModel(std::string* error) {
    struct Loaded {
        GnmHeadModel model;
        std::string error;
        bool ok = false;
    };
    static const Loaded loaded = [] {
        Loaded l;
        l.ok = parseGnmHead(assets::gnmHeadData, size_t(assets::gnmHeadData_size), l.model, l.error);
        return l;
    }();
    if (!loaded.ok && error) *error = loaded.error;
    return loaded.ok ? &loaded.model : nullptr;
}

void evaluateGnmHead(const GnmHeadModel& model, const GnmHeadParams& params, std::vector<glm::vec3>& out) {
    out = model.templatePositions;
    std::vector<float> identity(model.identity.size(), 0.0f);
    const float f = std::isfinite(params.feminine) ? std::clamp(params.feminine, -kGnmFeminineLimit, kGnmFeminineLimit)
                                                   : 0.0f;
    // (each shape slider clamped first, then the feminine direction and the ancestry mix added: the sum may pass the
    // sliders' range)
    for (size_t i = 0; i < identity.size(); ++i)
        identity[i] = (i < params.identity.size() ? clampParam(params.identity[i]) : 0.0f) +
                      (i < model.feminine.size() ? f * model.feminine[i] : 0.0f);
    const std::vector<float> mix = gnmAncestryMix(model, params.ancestry);
    for (size_t g = 0; g < model.ancestry.size(); ++g)
        for (size_t i = 0; i < identity.size() && i < model.ancestry[g].offset.size(); ++i)
            identity[i] += mix[g] * model.ancestry[g].offset[i];
    const float strength =
        std::isfinite(params.strength) ? std::clamp(params.strength, 0.0f, kGnmStrengthLimit) : 1.0f;
    for (float& x : identity) x *= strength;
    addComponents(out, model.identity, identity, false);
    addComponents(out, model.expression, params.expression);
}

GnmHeadParams randomGnmHeadParams(const GnmHeadModel& model, uint32_t seed) {
    GnmHeadParams p;
    p.identity.assign(model.identity.size(), 0.0f);
    if (model.faces.empty()) return p;
    std::mt19937 rng(seed);
    const GnmHeadModel::Face& f = model.faces[rng() % model.faces.size()];
    for (size_t i = 0; i < p.identity.size() && i < f.identity.size(); ++i)
        p.identity[i] = std::clamp(f.identity[i], -kGnmRandomLimit, kGnmRandomLimit);
    p.feminine = std::clamp(f.feminine, -kGnmFeminineLimit, kGnmFeminineLimit);
    p.strength = kGnmRandomStrength;
    // The face's mix as slider values: the largest weight at 1, the rest in proportion.
    float big = 0.0f;
    for (float w : f.ancestry) big = std::max(big, w);
    p.ancestry.clear();
    for (float w : f.ancestry) p.ancestry.push_back(big > 0.0f ? std::clamp(w / big, 0.0f, 1.0f) : kGnmAncestryDefault);
    return p;
}

std::vector<float> gnmAncestryMix(const GnmHeadModel& model, const std::vector<float>& sliders) {
    const size_t n = model.ancestry.size();
    std::vector<float> mix(n, n ? 1.0f / float(n) : 0.0f);
    float sum = 0.0f;
    for (size_t g = 0; g < n && g < sliders.size(); ++g)
        if (std::isfinite(sliders[g])) sum += std::clamp(sliders[g], 0.0f, 1.0f);
    if (sliders.size() < n || sum <= 1e-6f) return mix;
    for (size_t g = 0; g < n; ++g)
        mix[g] = std::isfinite(sliders[g]) ? std::clamp(sliders[g], 0.0f, 1.0f) / sum : 0.0f;
    return mix;
}

const GnmHeadModel::Preset* findGnmPreset(const GnmHeadModel& model, const std::string& name) {
    for (const auto& p : model.presets)
        if (p.name == name) return &p;
    return nullptr;
}

namespace {

uint64_t headShapeHash(const Document& doc) {
    uint64_t h = 0;
    for (int i = 0; i < doc.partCount(); ++i) h = h * 0x100000001b3ull ^ meshShapeHash(doc.partMesh(i));
    return h;
}

Json numbers(const std::vector<float>& v) {
    Json a = Json::array();
    for (const float x : v) a.push(double(x));
    return a;
}

// A file's list: at most `most` finite numbers (what is not one reads as 0).
std::vector<float> numbersFrom(const Json& j, size_t most) {
    std::vector<float> v;
    for (const Json& x : j.items()) {
        if (v.size() >= most) break;
        const float f = float(x.asNumber(0.0));
        v.push_back(std::isfinite(f) ? f : 0.0f);
    }
    return v;
}

float numberFrom(const Json& j, float fallback) {
    const float f = float(j.asNumber(double(fallback)));
    return std::isfinite(f) ? f : fallback;
}

} // namespace

bool gnmHeadSlidersLive(const Document& doc) {
    return doc.parametricHead && isGnmHeadScene(doc) && doc.parametricHead->sceneHash == headShapeHash(doc);
}

void writeGnmHeadSliders(const Document& doc, Json& manifest) {
    if (!gnmHeadSlidersLive(doc)) return;
    const GnmHeadParams& p = doc.parametricHead->params;
    Json head = Json::object();
    head.set("identity", numbers(p.identity));
    head.set("expression", numbers(p.expression));
    head.set("feminine", double(p.feminine));
    head.set("ancestry", numbers(p.ancestry));
    head.set("strength", double(p.strength));
    manifest.set("parametric_head", std::move(head));
}

void readGnmHeadSliders(Document& doc, const Json& manifest) {
    doc.parametricHead.reset();
    const Json& j = manifest["parametric_head"];
    if (!j.isObject() || !isGnmHeadScene(doc)) return;
    const GnmHeadModel& model = *gnmHeadModel();
    GnmHeadParams p;
    p.identity = numbersFrom(j["identity"], model.identity.size());
    p.expression = numbersFrom(j["expression"], model.expression.size());
    p.feminine = numberFrom(j["feminine"], 0.0f);
    p.ancestry = numbersFrom(j["ancestry"], kGnmAncestryNames.size());
    p.strength = numberFrom(j["strength"], 1.0f);
    std::vector<glm::vec3> all;
    evaluateGnmHead(model, p, all);
    for (int i = 0; i < doc.partCount(); ++i) {
        const Mesh& m = doc.partMesh(i);
        const size_t first = model.parts[size_t(i)].firstVertex;
        for (size_t v = 0; v < m.positions.size(); ++v) {
            const glm::vec3 d = glm::abs(m.positions[v] - all[first + v]);
            if (std::max({d.x, d.y, d.z}) > 0.001f) return; // (sculpted since: 10 micrometres, only float maths may differ)
        }
    }
    doc.parametricHead = ParametricHead{std::move(p), headShapeHash(doc)};
}

bool newGnmHead(Document& doc, const GnmHeadParams& params, int levels, std::string& error) {
    const GnmHeadModel* model = gnmHeadModel(&error);
    if (!model) return false;
    std::vector<glm::vec3> all;
    evaluateGnmHead(*model, params, all);
    levels = std::clamp(levels, 0, 4);
    std::vector<Mesh> meshes;
    for (const GnmHeadPart& p : model->parts) {
        meshes.push_back(partMesh(*model, p, all));
        for (int l = 0; l < levels; ++l)
            if (!subdivDivide(meshes.back(), true, error)) return false;
    }
    doc.setMesh(std::move(meshes[0]), model->parts[0].name);
    for (size_t i = 1; i < meshes.size(); ++i) doc.addPart(std::move(meshes[i]), model->parts[i].name, false);
    doc.selectPart(0);
    doc.path.clear();
    doc.parametricHead.reset();
    if (isGnmHeadScene(doc)) doc.parametricHead = ParametricHead{params, headShapeHash(doc)};
    return true;
}

bool isGnmHeadScene(const Document& doc) {
    const GnmHeadModel* model = gnmHeadModel();
    if (!model || doc.partCount() != int(model->parts.size())) return false;
    for (int i = 0; i < doc.partCount(); ++i) {
        const Mesh& m = doc.partMesh(i);
        const GnmHeadPart& p = model->parts[size_t(i)];
        if (doc.parts[size_t(i)].name != p.name || m.vertexCount() != p.vertexCount ||
            m.triangleCount() != size_t(p.quadCount) * 2 || !m.layers.empty() || subdivLevelCount(m) > 0)
            return false;
    }
    return true;
}

bool setGnmHeadShape(Document& doc, const GnmHeadParams& params) {
    if (!gnmHeadSlidersLive(doc)) return false;
    const GnmHeadModel& model = *gnmHeadModel();
    std::vector<glm::vec3> all;
    evaluateGnmHead(model, params, all);
    for (int i = 0; i < doc.partCount(); ++i) {
        const GnmHeadPart& p = model.parts[size_t(i)];
        Mesh& m = doc.partMesh(i);
        std::copy(all.begin() + p.firstVertex, all.begin() + p.firstVertex + p.vertexCount, m.positions.begin());
        std::vector<uint32_t> verts(p.vertexCount);
        for (uint32_t v = 0; v < p.vertexCount; ++v) verts[v] = v;
        m.updateNormals(verts); // (also marks them for the GPU)
        if (doc.checkedOut(i)) doc.bvhDirty = true;
        else doc.parts[size_t(i)].data->bvhDirty = true;
    }
    for (int i = 0; i < doc.partCount(); ++i) doc.partUndo(i).dropRedo(); // (it holds positions of the old shape)
    doc.parametricHead = ParametricHead{params, headShapeHash(doc)};
    doc.modified = true;
    return true;
}

bool parseGnmParamList(const std::string& text, std::vector<float>& out) {
    out.clear();
    const char* s = text.c_str();
    while (*s) {
        while (*s == ' ' || *s == ',' || *s == '\t' || *s == '\n') ++s;
        if (!*s) break;
        char* end = nullptr;
        const float v = std::strtof(s, &end);
        if (end == s || !std::isfinite(v)) return false;
        out.push_back(v);
        s = end;
    }
    return true;
}

bool writeGnmHeadStarterFile(const std::string& dir, std::string& error) {
    const std::filesystem::path p = pathFromUtf8(dir) / (std::string(kGnmHeadStarterId) + kProjectExtension);
    std::error_code ec;
    if (std::filesystem::exists(p, ec)) return true;
    Document d;
    if (!newGnmHead(d, {}, 0, error)) return false;
    return saveProject(pathToUtf8(p), d, error);
}

bool isGnmHeadStarterFile(const std::string& dir, const std::string& path) {
    if (dir.empty() || path.empty()) return false;
    const std::filesystem::path p = pathFromUtf8(path);
    return p.parent_path().lexically_normal() == pathFromUtf8(dir).lexically_normal() &&
           pathToUtf8(p.filename()) == std::string(kGnmHeadStarterId) + kProjectExtension;
}

void registerGnmHeadCommands(CommandRegistry& registry) {
    using T = ParamSpec::Type;
    auto readParams = [](const Args& a, GnmHeadParams& p, std::string& error) {
        if (!parseGnmParamList(argString(a, "shape"), p.identity) ||
            !parseGnmParamList(argString(a, "expression"), p.expression)) {
            error = "shape and expression are lists of numbers, e.g. \"1.2, -0.5, 0, 2\"";
            return false;
        }
        p.feminine = float(argNumber(a, "feminine", 0.0));
        p.strength = float(argNumber(a, "strength", 1.0));
        if (!parseGnmParamList(argString(a, "ancestry"), p.ancestry) || p.ancestry.size() > kGnmAncestryNames.size()) {
            error = "ancestry is up to 4 weights, 0..1 each (African, Asian, European, Middle Eastern)";
            return false;
        }
        if (!p.ancestry.empty()) p.ancestry.resize(kGnmAncestryNames.size(), 0.0f);
        const std::string preset = argString(a, "preset");
        if (!preset.empty()) {
            const GnmHeadModel* model = gnmHeadModel(&error);
            if (!model) return false;
            const GnmHeadModel::Preset* named = findGnmPreset(*model, preset);
            if (!named) {
                error = "Unknown expression preset \"" + preset + "\"";
                return false;
            }
            p.expression = named->expression;
        }
        return true;
    };
    const std::string shapeHelp = "Face shape: up to 40 numbers, each -2..2 (0 = the average head; the first "
                                  "ones change the most), comma-separated.";
    const std::string exprHelp = "Expression: up to 32 numbers, -2..2: 1-16 mouth and jaw, 17-24 left eye, 25-32 "
                                 "right eye.";
    std::string presetHelp = "A named expression (replaces expression):";
    for (size_t i = 0; i < kGnmPresetNames.size(); ++i) presetHelp += std::string(i ? ", " : " ") + kGnmPresetNames[i];
    presetHelp += ".";
    const std::string ancestryHelp = "Ancestry mix: 4 weights 0..1 for African, Asian, European, Middle Eastern (the "
                                     "four groups the head model was trained with), normalised; left out = an even "
                                     "mix. Missing weights are 0.";
    const std::string strengthHelp = "Strength (character): how far the face is from the average head, as a multiple "
                                     "of shape, feminine and ancestry (1 = as given, 0 = the average head, up to 3 = "
                                     "a caricature).";
    const std::string feminineHelp = "Masculine (-1, the average masculine face) to feminine (1, the average feminine "
                                     "one), added to the face shape; 0 = neither; out to -2..2 exaggerates it.";
    registry.add({"new_parametric_head",
                  "New scene from the Parametric Head: a realistic human head (skin, left and right eye, teeth and "
                  "tongue as Parts; closed, all quads with UVs; centimetres, standing on the ground) shaped by "
                  "face-shape, masculine-feminine, ancestry and expression values from a statistical head model. Without levels it stays reshapeable "
                  "(parametric_head_shape) until you divide or sculpt.",
                  {{"shape", T::String, shapeHelp, false},
                   {"expression", T::String, exprHelp, false},
                   {"feminine", T::Number, feminineHelp, false},
                   {"ancestry", T::String, ancestryHelp, false},
                   {"strength", T::Number, strengthHelp, false},
                   {"preset", T::String, presetHelp, false},
                   {"seed", T::Number, "A random face from this seed (overrides shape, feminine and ancestry; strength too unless given).", false},
                   {"levels", T::Number, "Subdivision levels to add (0-4; default 0: reshapeable).", false}},
                  [readParams](Document& doc, const Args& a) -> CommandResult {
                      GnmHeadParams p;
                      std::string error;
                      if (!readParams(a, p, error)) return {false, error};
                      if (a.count("seed")) {
                          const GnmHeadModel* model = gnmHeadModel(&error);
                          if (!model) return {false, error};
                          const GnmHeadParams r = randomGnmHeadParams(*model, uint32_t(std::clamp(argNumber(a, "seed", 0), 0.0, 4294967295.0)));
                          p.identity = r.identity;
                          p.feminine = r.feminine;
                          p.ancestry = r.ancestry;
                          if (!a.count("strength")) p.strength = r.strength;
                      }
                      if (!newGnmHead(doc, p, int(argNumber(a, "levels", 0)), error)) return {false, error};
                      size_t vertices = 0;
                      for (int i = 0; i < doc.partCount(); ++i) vertices += doc.partMesh(i).vertexCount();
                      return {true, "New Parametric Head (" + std::to_string(vertices) + " vertices, " +
                                        std::to_string(doc.partCount()) + " Parts)"};
                  }});
    registry.add({"parametric_head_shape",
                  "Reshape the Parametric Head made by new_parametric_head (before it is divided or sculpted): sets "
                  "its face shape and expression; parameters left out are 0. Not an undo step: call it again "
                  "with other numbers.",
                  {{"shape", T::String, shapeHelp, false},
                   {"expression", T::String, exprHelp, false},
                   {"feminine", T::Number, feminineHelp, false},
                   {"ancestry", T::String, ancestryHelp, false},
                   {"strength", T::Number, strengthHelp, false},
                   {"preset", T::String, presetHelp, false}},
                  [readParams](Document& doc, const Args& a) -> CommandResult {
                      GnmHeadParams p;
                      std::string error;
                      if (!readParams(a, p, error)) return {false, error};
                      if (!setGnmHeadShape(doc, p))
                          return {false, "The scene is not an unsculpted Parametric Head: start one with "
                                         "new_parametric_head"};
                      return {true, "Parametric Head reshaped"};
                  }});
    registerFaceFitCommands(registry); // parametric_head_from_landmarks (core/FaceFit.h)
}

} // namespace sf
