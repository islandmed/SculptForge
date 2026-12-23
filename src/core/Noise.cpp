// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Surface noise (core/Noise.h).
#include "core/Noise.h"

#include "core/AlphaCatalog.h"
#include "core/BrushAlpha.h"
#include "core/Deform.h"
#include "core/Json.h"
#include "core/Micro.h"
#include "core/FocusDetail.h"
#include "core/ThreadPool.h"
#include "core/UvBridge.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

namespace sf {

namespace {

using glm::vec3;

constexpr const char* kTypeNames[kNoiseTypeCount] = {"Bumps", "Ridges", "Cells", "Alpha"};

float hashFloat(int x, int y, int z, uint32_t seed) {
    uint32_t h = uint32_t(x) * 0x8da6b343u ^ uint32_t(y) * 0xd8163841u ^ uint32_t(z) * 0xcb1ab31fu ^ seed * 0x9E3779B9u;
    h ^= h >> 13;
    h *= 0x85EBCA6Bu;
    h ^= h >> 16;
    return float(h & 0xFFFFFF) / float(0xFFFFFF) * 2.0f - 1.0f;
}

// Distance to the nearest of one point scattered in each unit cell (the 27 cells around p).
float cellDistance(const vec3& p, uint32_t seed) {
    const vec3 f = glm::floor(p);
    const int x = int(f.x), y = int(f.y), z = int(f.z);
    float best = 9.0f;
    for (int dz = -1; dz <= 1; ++dz)
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const int cx = x + dx, cy = y + dy, cz = z + dz;
                const vec3 q(float(cx) + 0.5f + 0.5f * hashFloat(cx, cy, cz, seed),
                             float(cy) + 0.5f + 0.5f * hashFloat(cx, cy, cz, seed + 101),
                             float(cz) + 0.5f + 0.5f * hashFloat(cx, cy, cz, seed + 202));
                const vec3 d = q - p;
                best = std::min(best, glm::dot(d, d));
            }
    return std::sqrt(best);
}

bool looksLikePath(const std::string& s) {
    return s.find('/') != std::string::npos || s.find('\\') != std::string::npos || s.find('.') != std::string::npos;
}

} // namespace

float alphaWrapped(const BrushAlpha& a, float u, float v) {
    if (a.values.empty() || a.width <= 0 || a.height <= 0) return 0.5f;
    const float px = (u - std::floor(u)) * float(a.width) - 0.5f;
    const float py = (v - std::floor(v)) * float(a.height) - 0.5f;
    const float fx = std::floor(px), fy = std::floor(py);
    const float tx = px - fx, ty = py - fy;
    auto wrap = [](int i, int n) { return ((i % n) + n) % n; };
    const int x0 = wrap(int(fx), a.width), x1 = wrap(int(fx) + 1, a.width);
    const int y0 = wrap(int(fy), a.height), y1 = wrap(int(fy) + 1, a.height);
    auto at = [&](int x, int y) { return a.values[size_t(y) * size_t(a.width) + size_t(x)]; };
    const float top = at(x0, y0) + (at(x1, y0) - at(x0, y0)) * tx;
    const float bottom = at(x0, y1) + (at(x1, y1) - at(x0, y1)) * tx;
    return top + (bottom - top) * ty;
}

float alphaMean(const BrushAlpha& a) {
    double sum = 0.0;
    for (float v : a.values) sum += v;
    return a.values.empty() ? 0.5f : float(sum / double(a.values.size()));
}

std::shared_ptr<const BrushAlpha> loadPatternAlpha(const std::string& name, std::string& error, bool wait) {
    BrushAlpha a;
    // (a name can come from a project file: never a network share; Windows takes the two separators mixed too)
    const auto sep = [](char c) { return c == '/' || c == '\\'; };
    if (name.size() >= 2 && sep(name[0]) && sep(name[1])) {
        error = "Noise: an alpha on a network path is not loaded: copy it to this computer";
        return nullptr;
    }
    if (looksLikePath(name)) {
        std::string err;
        if (!BrushAlpha::fromFile(name, name, false, a, err, 1024)) error = "Noise: " + err;
    } else if (!BrushAlpha::builtin(name, a)) {
        error = "Noise: no built-in alpha named '" + name + "'";
    }
    if (wait) BrushAlpha::finishCreature(a, true); // (a built-in still being made: wait for the full one)
    if (error.empty() && a.empty()) // (Round: no pattern to tile, the noise would be flat)
        error = "Noise: the alpha '" + a.name + "' has no pattern to tile: pick a patterned alpha";
    if (!error.empty()) return nullptr;
    a.tileX = a.tileY = 1;
    return std::make_shared<const BrushAlpha>(std::move(a));
}

float valueNoise3(const vec3& p, uint32_t seed) {
    const vec3 f = glm::floor(p);
    const vec3 t = p - f;
    const vec3 u = t * t * (3.0f - 2.0f * t);
    const int x = int(f.x), y = int(f.y), z = int(f.z);
    auto h = [&](int dx, int dy, int dz) { return hashFloat(x + dx, y + dy, z + dz, seed); };
    const float a = glm::mix(glm::mix(h(0, 0, 0), h(1, 0, 0), u.x), glm::mix(h(0, 1, 0), h(1, 1, 0), u.x), u.y);
    const float b = glm::mix(glm::mix(h(0, 0, 1), h(1, 0, 1), u.x), glm::mix(h(0, 1, 1), h(1, 1, 1), u.x), u.y);
    return glm::mix(a, b, u.z);
}

const char* noiseTypeName(NoiseType t) {
    const int i = int(t);
    return i >= 0 && i < kNoiseTypeCount ? kTypeNames[i] : "Bumps";
}

bool noiseTypeFromName(const std::string& name, NoiseType& t) {
    std::string lower = name;
    for (char& c : lower) c = char(std::tolower(static_cast<unsigned char>(c)));
    for (int i = 0; i < kNoiseTypeCount; ++i) {
        std::string k = kTypeNames[i];
        for (char& c : k) c = char(std::tolower(static_cast<unsigned char>(c)));
        if (k == lower) {
            t = NoiseType(i);
            return true;
        }
    }
    return false;
}

bool NoiseSettings::operator==(const NoiseSettings& o) const {
    return type == o.type && scale == o.scale && strength == o.strength && detail == o.detail && seed == o.seed &&
           maskMagnify == o.maskMagnify && symmetric == o.symmetric && throughUvs == o.throughUvs && curve == o.curve && alpha == o.alpha;
}

std::string noiseCurveText(const PressurePoints& c) {
    std::string s;
    char buf[48];
    for (int i = 0; i < c.count; ++i) {
        std::snprintf(buf, sizeof buf, "%s%g,%g", i ? ";" : "", double(c.points[size_t(i)].x), double(c.points[size_t(i)].y));
        s += buf;
    }
    return s;
}

PressurePoints noiseCurveFromText(const std::string& text) {
    PressurePoints c;
    std::vector<glm::vec2> pts;
    std::stringstream ss(text);
    std::string item;
    while (std::getline(ss, item, ';')) {
        float x = 0.0f, y = 0.0f;
        if (std::sscanf(item.c_str(), " %f , %f", &x, &y) != 2 || !std::isfinite(x) || !std::isfinite(y))
            return PressurePoints::linear();
        pts.push_back({x, y});
    }
    if (pts.size() < 2 || pts.size() > size_t(PressurePoints::kMaxPoints)) return PressurePoints::linear();
    c.count = int(pts.size());
    for (size_t i = 0; i < pts.size(); ++i) c.points[i] = pts[i];
    c.sort();
    return c;
}

Json NoiseSettings::toJson() const {
    Json j = Json::object();
    j.set("type", Json(std::string(noiseTypeName(type))));
    j.set("scale", Json(double(scale)));
    j.set("strength", Json(double(strength)));
    j.set("detail", Json(detail));
    j.set("seed", Json(double(seed)));
    j.set("mask_magnify", Json(double(maskMagnify)));
    j.set("symmetric", Json(symmetric));
    j.set("through_uvs", Json(throughUvs));
    j.set("curve", curve.toJson());
    j.set("alpha", Json(alpha));
    return j;
}

NoiseSettings NoiseSettings::fromJson(const Json& j) {
    NoiseSettings s;
    if (!j.isObject()) return s;
    NoiseType t;
    if (j["type"].isString() && noiseTypeFromName(j["type"].asString(), t)) s.type = t;
    s.scale = std::clamp(float(j["scale"].asNumber(s.scale)), 1.0f, 2000.0f);
    s.strength = std::clamp(float(j["strength"].asNumber(s.strength)), -100.0f, 100.0f);
    s.detail = std::clamp(int(j["detail"].asNumber(s.detail)), 1, 6);
    s.seed = uint32_t(std::clamp(j["seed"].asNumber(s.seed), 0.0, 4294967295.0));
    s.maskMagnify = std::clamp(float(j["mask_magnify"].asNumber(s.maskMagnify)), 0.0f, 10.0f);
    s.symmetric = j["symmetric"].asBool(s.symmetric);
    s.throughUvs = j["through_uvs"].asBool(s.throughUvs);
    if (j["curve"].isArray()) s.curve = PressurePoints::fromJson(j["curve"]);
    if (j["alpha"].isString() && !j["alpha"].asString().empty()) s.alpha = j["alpha"].asString();
    return s;
}

Args NoiseSettings::toArgs() const {
    Args a;
    a["type"] = std::string(noiseTypeName(type));
    a["scale"] = double(scale);
    a["strength"] = double(strength);
    a["detail"] = double(detail);
    a["seed"] = double(seed);
    a["mask_magnify"] = double(maskMagnify);
    a["symmetric"] = symmetric;
    a["through_uvs"] = throughUvs;
    a["curve"] = noiseCurveText(curve);
    if (type == NoiseType::Alpha) a["alpha"] = alpha;
    return a;
}

NoiseSettings NoiseSettings::fromArgs(const Args& a) {
    NoiseSettings s;
    NoiseType t;
    if (noiseTypeFromName(argString(a, "type", "Bumps"), t)) s.type = t;
    s.scale = std::clamp(float(argNumber(a, "scale", s.scale)), 1.0f, 2000.0f);
    s.strength = std::clamp(float(argNumber(a, "strength", s.strength)), -100.0f, 100.0f);
    s.detail = std::clamp(int(argNumber(a, "detail", s.detail)), 1, 6);
    s.seed = uint32_t(std::clamp(argNumber(a, "seed", s.seed), 0.0, 4294967295.0));
    s.maskMagnify = std::clamp(float(argNumber(a, "mask_magnify", s.maskMagnify)), 0.0f, 10.0f);
    s.symmetric = argBool(a, "symmetric", s.symmetric);
    s.throughUvs = argBool(a, "through_uvs", s.throughUvs);
    const std::string curve = argString(a, "curve");
    if (!curve.empty()) s.curve = noiseCurveFromText(curve);
    const std::string alpha = argString(a, "alpha");
    if (!alpha.empty()) s.alpha = alpha;
    return s;
}

std::vector<ParamSpec> noiseParams() {
    using T = ParamSpec::Type;
    return {
        {"type", T::String, "Bumps, Ridges, Cells or Alpha (default Bumps).", false},
        {"scale", T::Number, "Noise features across the Part (1-2000, default 40).", false},
        {"strength", T::Number,
         "Largest offset, percent of the Part's size (default 0.5; negative turns it inside out).", false},
        {"detail", T::Number, "Octaves, each finer and fainter (1-6, default 3; not for Alpha).", false},
        {"seed", T::Number, "Random seed (default 1).", false},
        {"mask_magnify", T::Number,
         "What the mask does: 0 holds masked parts, 1 ignores the mask, above 1 makes the noise stronger where masked "
         "(0-10, default 0).",
         false},
        {"symmetric", T::Bool, "The same noise on both sides of X = 0 (default false).", false},
        {"curve", T::String, "Curve points x,y (0-1) separated by ';' (default 0,0;1,1). Output 0.5 = no change.", false},
        {"alpha", T::String, "Alpha type: a built-in alpha's name or an image file's path (default Noise).", false},
        {"through_uvs", T::Bool,
         "Alpha type: tile the alpha through the Part's UVs, island borders joined so no seam shows (default false: "
         "from three sides).",
         false},
    };
}

std::vector<const CatalogAlpha*> noiseSeamlessAlphas() {
    std::vector<const CatalogAlpha*> out;
    for (const char* family : alphaFamilies())
        for (const CatalogAlpha& c : alphaCatalog())
            if (c.tiling == AlphaTiling::Seamless && std::string_view(c.family) == family) out.push_back(&c);
    return out;
}

NoiseField::NoiseField(const NoiseSettings& s, const AABB& bounds, std::shared_ptr<const BrushAlpha> alpha, bool wait)
    : settings(s), alpha_(std::move(alpha)) {
    const float diag = std::max(glm::length(bounds.extent()), 1e-6f);
    amplitude = s.strength * 0.01f * diag;
    frequency = s.scale / diag;
    magnify = s.maskMagnify;
    if (s.type == NoiseType::Alpha && !alpha_) alpha_ = loadPatternAlpha(s.alpha, error, wait);
}

bool NoiseField::bindMesh(const Mesh& m) {
    if (!ok() || !throughUvs()) return ok();
    const float diag = std::max(glm::length(m.bounds().extent()), 1e-6f);
    // Half a tile each side of a cut, at most 5% of the Part.
    auto bridge = std::make_shared<UvBridge>(m, std::min(0.5f / frequency, 0.05f * diag));
    if (!bridge->ok()) {
        error = "Noise: this Part has no UVs: unwrap it first (Tool > UV), or turn Through UVs off";
        return false;
    }
    tiles_ = frequency / bridge->uvPerWorld();
    mean_ = alpha_ ? alphaMean(*alpha_) : 0.5f;
    bridge_ = std::move(bridge);
    return true;
}

float NoiseField::surfaceValue(uint32_t t, const vec3& p, const vec3& n, const glm::vec2& uv) const {
    if (!bridge_ || !alpha_) return value(p, n);
    const float o = float((settings.seed * 7u) % 997u) * 0.618034f;
    const BrushAlpha& a = *alpha_;
    return settings.curve.apply(bridge_->sample(t, p, uv, mean_, [&](const glm::vec2& q) {
        return alphaWrapped(a, q.x * tiles_ + o, -q.y * tiles_ + o);
    }));
}

float NoiseField::vertexValue(const Mesh& m, uint32_t v) const {
    if (!bridge_) return value(m.positions[v], m.normals[v]);
    const uint32_t c = bridge_->vertexCorner(v);
    return surfaceValue(c / 3, m.positions[v], m.normals[v], m.uvs[c]);
}

// One octave's value 0..1.
float NoiseField::source(const vec3& p, const vec3& n, uint32_t seed) const {
    switch (settings.type) {
    case NoiseType::Bumps: return std::clamp(0.5f + 0.75f * valueNoise3(p, seed), 0.0f, 1.0f);
    case NoiseType::Ridges: return 1.0f - std::abs(valueNoise3(p, seed));
    case NoiseType::Cells: return 1.0f - std::min(cellDistance(p, seed), 1.0f);
    case NoiseType::Alpha: {
        if (!alpha_) return 0.5f;
        // Three axis planes, blended by how squarely the surface faces each (sharpened, so a side shows one plane).
        vec3 w = glm::abs(n);
        w *= w;
        w *= w;
        const float sum = w.x + w.y + w.z;
        w = sum > 1e-12f ? w / sum : vec3(1.0f / 3.0f);
        // (each octave shifted by its seed, so the repeats don't line up)
        const float o = float(seed % 997u) * 0.618034f;
        const BrushAlpha& a = *alpha_;
        return w.x * alphaWrapped(a, p.z + o, p.y + o) + w.y * alphaWrapped(a, p.x + o, p.z + o) +
               w.z * alphaWrapped(a, p.x + o, p.y + o);
    }
    }
    return 0.5f;
}

float NoiseField::value(vec3 p, vec3 n) const {
    if (settings.symmetric) p.x = std::abs(p.x), n.x = std::abs(n.x);
    vec3 q = p * frequency;
    float sum = 0.0f, total = 0.0f, w = 1.0f;
    const int octaves = settings.type == NoiseType::Alpha ? 1 : std::clamp(settings.detail, 1, 6); // (an alpha: as it is)
    for (int o = 0; o < octaves; ++o) {
        sum += w * source(q, n, settings.seed * 7u + uint32_t(o));
        total += w;
        w *= 0.5f;
        q = q * 2.03f + vec3(17.1f, 5.3f, 9.7f); // (off the lattice of the octave before)
    }
    return settings.curve.apply(sum / total);
}

std::vector<vec3> noisePositions(const Mesh& m, const NoiseField& f) {
    std::vector<vec3> P = m.positions;
    const bool hidden = m.hasHidden(), masked = m.hasMask(), normals = m.normals.size() == P.size();
    poolFor(P.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            const uint32_t v = uint32_t(i);
            if (hidden && m.vertexHidden(v)) continue;
            const float w = masked ? f.weight(m.mask[v]) : 1.0f;
            if (w == 0.0f || !normals) continue;
            P[i] += m.normals[i] * (f.toHeight(f.vertexValue(m, v)) * w);
        }
    }, 4096);
    return P;
}

void noiseMicro(const Mesh& src, MicroMesh& out, const NoiseField& f) {
    const MicroMesh& in = *src.micro;
    if (&out != &in) { // (a copy: start from the source's displacement)
        out.disp = in.disp;
        out.step = in.step;
        out.triRange = in.triRange;
        out.rangeMax = in.rangeMax;
    } else if (out.focus) {
        out.focus->ensureAllFull(out, true);
    }
    out.ensureTopology(src);
    out.widen(float(out.rangeMax) * out.step + std::abs(f.amplitude) * std::max(1.0f, f.magnify) * 1.05f);
    const uint32_t n = out.n, S = out.samples;
    const bool masked = in.hasMask();
    poolFor(out.baseTriangles, [&](size_t b0, size_t e0) {
        MicroTriangle T;
        for (size_t tt = b0; tt < e0; ++tt) {
            const uint32_t t = uint32_t(tt);
            if (src.triangleHidden(t)) continue;
            T.set(src, t, n);
            const bool uvs = f.throughUvs();
            int16_t* g = out.disp.data() + size_t(t) * S;
            const uint8_t* mk = masked ? in.mask.data() + size_t(t) * S : nullptr;
            uint32_t idx = 0;
            int r = out.triRange[t];
            for (uint32_t j = 0; j <= n; ++j)
                for (uint32_t i = 0; i + j <= n; ++i, ++idx) {
                    const float w = mk ? f.weight(float(mk[idx]) / 255.0f) : 1.0f;
                    if (w == 0.0f) continue;
                    vec3 s, nn;
                    T.eval(i, j, s, nn);
                    const float d0 = float(g[idx]) * out.step;
                    float h;
                    if (uvs) {
                        const float u = float(i) / float(n), vv = float(j) / float(n);
                        const glm::vec2 uv = src.uvs[t * 3] * (1.0f - u - vv) + src.uvs[t * 3 + 1] * u + src.uvs[t * 3 + 2] * vv;
                        // (bridged on the base surface: the cuts are its edges)
                        h = f.toHeight(f.surfaceValue(t, s, nn, uv));
                    } else {
                        h = f.height(s + nn * d0, nn);
                    }
                    const float d = d0 + h * w;
                    const long q = std::clamp(std::lround(d / out.step), -32767L, 32767L);
                    g[idx] = int16_t(q);
                    r = std::max(r, int(std::abs(q)));
                }
            out.triRange[t] = uint16_t(r);
        }
    }, 256);
    for (uint16_t r : out.triRange) out.rangeMax = std::max(out.rangeMax, r);
    out.markAllDirty();
    ++out.revision;
}

void registerNoiseCommands(CommandRegistry& reg) {
    reg.add({"noise_apply",
             "Surface noise on the active Part: procedural (Bumps, Ridges, Cells) or an alpha tiled over the surface, "
             "shaped by a curve, as displacement along the normals (on its micro level when it has one). Respects the "
             "mask (see mask_magnify) and hidden faces. One undo step.",
             noiseParams(),
             [](Document& doc, const Args& a) -> CommandResult {
                 const NoiseSettings s = NoiseSettings::fromArgs(a);
                 Mesh& m = doc.mesh;
                 if (m.vertexCount() == 0) return {false, "Noise: the active Part is empty"};
                 if (doc.sculptor.strokeActive()) return {false, "Noise: finish the stroke first"};
                 NoiseField f(s, m.bounds());
                 if (!f.bindMesh(m)) return {false, f.error};
                 if (m.micro) {
                     UndoRecord r;
                     r.label = "Noise";
                     r.micro = microCaptureAll(m);
                     noiseMicro(m, mutableMicro(m), f);
                     doc.undo.push(std::move(r));
                     doc.modified = true;
                     return {true, "Noise on " + std::to_string(microTriangleCount(m)) + " micro triangles"};
                 }
                 std::string error;
                 if (!canDeformActivePart(doc, "Noise", error)) return {false, error};
                 const size_t moved = commitDeformedPositions(doc, noisePositions(m, f), "Noise", true, error);
                 if (!moved) return {false, error};
                 return {true, "Noise moved " + std::to_string(moved) + " vertices"};
             }});
}

} // namespace sf
