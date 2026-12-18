// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/GnmHead.h"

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
                   const std::vector<float>& weights) {
    const size_t nv = out.size();
    for (size_t c = 0; c < comps.size() && c < weights.size(); ++c) {
        const float w = clampParam(weights[c]);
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
    if (!raw || len <= 8 || std::memcmp(raw.get(), "SFGNMH01", 8) != 0) {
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
    if (!r.need(size_t(nv) * 12 + size_t(nq) * 16 + size_t(nq) * 32 + size_t(nv) * 4)) {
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
    addComponents(out, model.identity, params.identity);
    addComponents(out, model.expression, params.expression);
}

GnmHeadParams randomGnmHeadParams(const GnmHeadModel& model, uint32_t seed, float spread) {
    std::mt19937 rng(seed);
    GnmHeadParams p;
    p.identity.resize(model.identity.size());
    spread = std::clamp(spread, 0.0f, 1.0f);
    // Box-Muller from the raw generator (std::normal_distribution differs between standard libraries).
    for (size_t i = 0; i < p.identity.size(); ++i) {
        const double u1 = (double(rng()) + 1.0) / 4294967297.0, u2 = double(rng()) / 4294967296.0;
        p.identity[i] = clampParam(float(std::sqrt(-2.0 * std::log(u1)) * std::cos(6.283185307179586 * u2)) * spread);
    }
    return p;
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
    if (!isGnmHeadScene(doc)) return false;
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
        return true;
    };
    const std::string shapeHelp = "Face shape: up to 40 numbers, each about -3..3 (0 = the average head; the first "
                                  "ones change the most), comma-separated.";
    const std::string exprHelp = "Expression: up to 32 numbers, -3..3: 1-16 mouth and jaw, 17-24 left eye, 25-32 "
                                 "right eye.";
    registry.add({"new_parametric_head",
                  "New scene from the Parametric Head: a realistic human head (skin, left and right eye as Parts; "
                  "all quads with UVs; centimetres, standing on the ground) shaped by face-shape and expression "
                  "numbers from a statistical head model. Without levels it stays reshapeable "
                  "(parametric_head_shape) until you divide or sculpt.",
                  {{"shape", T::String, shapeHelp, false},
                   {"expression", T::String, exprHelp, false},
                   {"seed", T::Number, "A random face from this seed (overrides shape).", false},
                   {"levels", T::Number, "Subdivision levels to add (0-4; default 0: reshapeable).", false}},
                  [readParams](Document& doc, const Args& a) -> CommandResult {
                      GnmHeadParams p;
                      std::string error;
                      if (!readParams(a, p, error)) return {false, error};
                      if (a.count("seed")) {
                          const GnmHeadModel* model = gnmHeadModel(&error);
                          if (!model) return {false, error};
                          p.identity = randomGnmHeadParams(*model, uint32_t(argNumber(a, "seed", 0))).identity;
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
                  {{"shape", T::String, shapeHelp, false}, {"expression", T::String, exprHelp, false}},
                  [readParams](Document& doc, const Args& a) -> CommandResult {
                      GnmHeadParams p;
                      std::string error;
                      if (!readParams(a, p, error)) return {false, error};
                      if (!setGnmHeadShape(doc, p))
                          return {false, "The scene is not an unsculpted Parametric Head: start one with "
                                         "new_parametric_head"};
                      return {true, "Parametric Head reshaped"};
                  }});
}

} // namespace sf
