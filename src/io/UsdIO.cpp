// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "io/UsdIO.h"

#include "core/Multires.h"
#include "core/PaintLayer.h"
#include "core/SelectionSets.h"
#include "core/Skeleton.h"
#include "core/Units.h"
#include "io/TextureExport.h"
#include "io/Zip.h"
#include "core/Utf8Path.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <chrono>
#include <random>
#include <map>
#include <set>
#include <string_view>
#include <unordered_map>

namespace sf {

namespace {

std::filesystem::path fsPath(const std::string& s) { return std::filesystem::path(std::u8string(s.begin(), s.end())); }

std::string lowerExtension(const std::string& path) {
    std::string ext = pathToUtf8(fsPath(path).extension());
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return ext;
}

// ---------------------------------------------------------------- writing

struct Writer {
    std::string s;
    int depth = 0;

    void line(std::string_view text) {
        s.append(size_t(depth) * 4, ' ');
        s.append(text);
        s += '\n';
    }
    void indent() { s.append(size_t(depth) * 4, ' '); }
    void num(double v) {
        if (!std::isfinite(v)) v = 0.0;
        char b[32];
        const int n = std::snprintf(b, sizeof b, "%.9g", v);
        s.append(b, size_t(n));
    }
    void vec3(const glm::vec3& v) {
        s += '(';
        num(v.x);
        s += ", ";
        num(v.y);
        s += ", ";
        num(v.z);
        s += ')';
    }
    void vec2(const glm::vec2& v) {
        s += '(';
        num(v.x);
        s += ", ";
        num(v.y);
        s += ')';
    }
    void quat(const glm::quat& q) { // USD text order is (real, i, j, k)
        s += '(';
        num(q.w);
        s += ", ";
        num(q.x);
        s += ", ";
        num(q.y);
        s += ", ";
        num(q.z);
        s += ')';
    }
    template <class T, class F> void array(std::string_view decl, const std::vector<T>& values, F&& each) {
        indent();
        s.append(decl);
        s += " = [";
        for (size_t i = 0; i < values.size(); ++i) {
            if (i) s += ", ";
            each(values[i]);
        }
        s += "]\n";
    }
    void open(std::string_view header) {
        line(header);
        line("{");
        ++depth;
    }
    void close() {
        --depth;
        line("}");
    }
};

std::string quoted(const std::string& t) { return "\"" + t + "\""; }
// A string literal for any text (quotes, backslashes and control characters escaped).
std::string usdQuoted(const std::string& t) {
    std::string out = "\"";
    for (unsigned char c : t) {
        if (c == '"' || c == '\\') out += '\\';
        if (c < 0x20) out += ' ';
        else out += char(c);
    }
    return out + "\"";
}

void writeExtent(Writer& w, const AABB& b) {
    w.indent();
    w.s += "float3[] extent = [";
    w.vec3(b.valid() ? b.min : glm::vec3(0.0f));
    w.s += ", ";
    w.vec3(b.valid() ? b.max : glm::vec3(0.0f));
    w.s += "]\n";
}

// Paint layers (core/PaintLayer.h) of the mesh, inside its Mesh prim: each as its own colour attribute, a vertex primvar
// `sculptforge_paintBase` (color3f) and `sculptforge_paint<k>` (color4f: linear RGB + coverage, k from 1, bottom to top), with the
// names and settings as `sculptforge:paintLayers` / `paintLayerOpacity` / `paintLayerBlend` / `paintLayerFlags` (1 visible,
// 2 locked). `primvars:displayColor` stays the flattened colour.
void writePaintLayers(Writer& w, const Mesh& mesh) {
    if (!paintStackExportable(mesh)) return;
    auto vertexInterpolation = [&] {
        w.s.pop_back();
        w.s += " (\n";
        w.line("    interpolation = \"vertex\"");
        w.line(")");
    };
    std::vector<std::string> names, blends;
    std::vector<float> opacity;
    std::vector<int> flags;
    for (const PaintLayer& l : mesh.paintLayers) {
        names.push_back(paintLayerFileName(l.name));
        blends.push_back(blendModeId(l.blend));
        opacity.push_back(l.opacity);
        flags.push_back((l.visible ? 1 : 0) | (l.locked ? 2 : 0));
    }
    w.array("uniform token[] sculptforge:paintLayers", names, [&](const std::string& n) { w.s += usdQuoted(n); });
    w.array("float[] sculptforge:paintLayerOpacity", opacity, [&](float v) { w.num(v); });
    w.array("uniform token[] sculptforge:paintLayerBlend", blends, [&](const std::string& n) { w.s += usdQuoted(n); });
    w.array("int[] sculptforge:paintLayerFlags", flags, [&](int v) { w.s += std::to_string(v); });
    w.array("color3f[] primvars:sculptforge_paintBase", mesh.paintBase, [&](const glm::vec3& c) { w.vec3(c); });
    vertexInterpolation();
    for (size_t k = 0; k < mesh.paintLayers.size(); ++k) {
        const PaintLayer& l = mesh.paintLayers[k];
        std::vector<glm::vec4> rgba(l.color.size());
        for (size_t v = 0; v < rgba.size(); ++v) rgba[v] = glm::vec4(l.color[v], l.alpha[v]);
        w.array("color4f[] primvars:sculptforge_paint" + std::to_string(k + 1), rgba, [&](const glm::vec4& c) {
            w.s += '(';
            for (int i = 0; i < 4; ++i) {
                if (i) w.s += ", ";
                w.num(c[i]);
            }
            w.s += ')';
        });
        vertexInterpolation();
    }
}

// Selection Sets (core/SelectionSets.h) of the mesh, inside its Mesh prim: their names and channels as
// `sculptforge:selectionSets` / `sculptforge:selectionSetChannels`, the mask and vertex paint of set k as vertex
// primvars `sculptforge_set<k>_mask` / `_color`, its shown faces as the GeomSubset `sculptforge_set<k>_visible` and
// its face groups as a partition of GeomSubsets `sculptforge_set<k>_group<id>`. UVs and shapes aren't written (they
// travel in projects and .sfsets files). `triFace`: the face each triangle was written in.
void writeSelectionSets(Writer& w, const Mesh& mesh, std::vector<uint32_t> triFace, size_t faceCount) {
    if (!mesh.selectionSets || mesh.selectionSets->sets.empty()) return;
    for (uint32_t t = 0; t < triFace.size(); ++t) // the second half of a quad is in its partner's face
        if (triFace[t] == ~0u && mesh.quadPartnerAt(t) != Mesh::kNoQuad) triFace[t] = triFace[mesh.quadPartnerAt(t)];
    constexpr uint32_t kChannels = kSetMask | kSetPaint | kSetVisibility | kSetFaceGroups;
    std::vector<std::string> names, channels;
    std::vector<SelectionSetData> data;
    for (const auto& set : mesh.selectionSets->sets) {
        SelectionSetData d;
        std::string error;
        if (!(set->channels & kChannels) || !selectionSetAt(mesh, *set, kChannels, d, error)) continue;
        names.push_back(set->name);
        channels.push_back(setChannelNames(d.channels));
        data.push_back(std::move(d));
    }
    if (names.empty()) return;
    w.array("uniform token[] sculptforge:selectionSets", names, [&](const std::string& n) { w.s += usdQuoted(n); });
    w.array("uniform token[] sculptforge:selectionSetChannels", channels, [&](const std::string& n) { w.s += usdQuoted(n); });
    auto faceSubset = [&](const std::string& name, const std::string& family, auto inSubset, bool partition) {
        std::vector<uint8_t> in(faceCount, 0);
        for (uint32_t t = 0; t < triFace.size(); ++t)
            if (triFace[t] < faceCount && inSubset(t)) in[triFace[t]] = 1;
        std::vector<uint32_t> indices;
        for (uint32_t f = 0; f < faceCount; ++f)
            if (in[f]) indices.push_back(f);
        w.s += '\n';
        w.open("def GeomSubset \"" + name + "\"");
        w.line("uniform token elementType = \"face\"");
        w.line("uniform token familyName = \"" + family + "\"");
        if (partition) w.line("uniform token familyType = \"partition\"");
        w.array("int[] indices", indices, [&](uint32_t f) { w.s += std::to_string(f); });
        w.close();
    };
    for (size_t k = 0; k < data.size(); ++k) {
        const SelectionSetData& d = data[k];
        const std::string base = "sculptforge_set" + std::to_string(k);
        if (!d.mask.empty()) {
            w.array("float[] primvars:" + base + "_mask", d.mask, [&](float v) { w.num(v); });
            w.s.pop_back();
            w.s += " (\n";
            w.line("    interpolation = \"vertex\"");
            w.line(")");
        }
        if (!d.colors.empty()) {
            w.array("color3f[] primvars:" + base + "_color", d.colors, [&](const glm::vec3& c) { w.vec3(c); });
            w.s.pop_back();
            w.s += " (\n";
            w.line("    interpolation = \"vertex\"");
            w.line(")");
        }
    }
    for (size_t k = 0; k < data.size(); ++k) {
        const SelectionSetData& d = data[k];
        const std::string base = "sculptforge_set" + std::to_string(k);
        if (!d.hidden.empty())
            faceSubset(base + "_visible", "sculptforge:set" + std::to_string(k) + ":visibility",
                       [&](uint32_t t) { return d.hidden[t] == 0; }, false);
        if (!d.facegroups.empty()) {
            std::vector<uint32_t> ids = d.facegroups;
            std::sort(ids.begin(), ids.end());
            ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
            for (uint32_t id : ids)
                faceSubset(base + "_group" + std::to_string(id), "sculptforge:set" + std::to_string(k) + ":facegroups",
                           [&](uint32_t t) { return d.facegroups[t] == id; }, true);
        }
    }
}

// One mesh prim `prim` under the root (a SkelRoot holding the Mesh when it has blend shapes).
// xformOp:transform and its order for a prim placed by `m` (nothing for the identity).
void writeTransform(Writer& w, const glm::mat4& m, bool always = false) {
    if (m == glm::mat4(1.0f) && !always) return;
    w.indent();
    w.s += "matrix4d xformOp:transform = (";
    for (int col = 0; col < 4; ++col) { // USD rows are glm columns (row-vector convention)
        w.s += col ? ", (" : "(";
        for (int r = 0; r < 4; ++r) {
            if (r) w.s += ", ";
            w.num(m[col][r]);
        }
        w.s += ')';
    }
    w.s += ")\n";
    w.line("uniform token[] xformOpOrder = [\"xformOp:transform\"]");
}

void writeMesh(Writer& w, const Mesh& mesh, const std::string& root, const std::string& prim, const std::string& material,
               const MorphAnimation* animation, const glm::mat4& transform = glm::mat4(1.0f), const AiProvenance* ai = nullptr) {
    const bool skinned = !mesh.layers.empty();
    const std::string meshPath = skinned ? "/" + root + "/" + prim + "/Mesh" : "/" + root + "/" + prim;
    // Unique, valid prim names for the blend shapes, and the layer names as the shape tokens (a token may hold any text,
    // so "Brow Up #2" or a non-ASCII name comes back from an import unchanged; quotes, backslashes and controls become "_").
    std::vector<std::string> shapeNames, tokenNames;
    std::set<std::string> used, usedTokens;
    for (const auto& l : mesh.layers) {
        std::string n = usdIdentifier(l.name), unique = n;
        for (int k = 2; used.count(unique); ++k) unique = n + "_" + std::to_string(k);
        used.insert(unique);
        shapeNames.push_back(unique);
        std::string t = l.name.empty() ? unique : l.name;
        for (char& c : t)
            if (c == '"' || c == '\\' || static_cast<unsigned char>(c) < 0x20) c = '_';
        std::string uniqueToken = t;
        for (int k = 2; usedTokens.count(uniqueToken); ++k) uniqueToken = t + "_" + std::to_string(k);
        usedTokens.insert(uniqueToken);
        tokenNames.push_back(uniqueToken);
    }

    Mesh base;
    base.positions = mesh.basePositions();
    base.triangles = mesh.triangles;
    base.rebuildTopology();
    base.recomputeAllNormals();

    if (skinned) {
        w.open("def SkelRoot \"" + prim + "\"");
        writeTransform(w, transform);
    }
    w.line("def Mesh \"" + (skinned ? std::string("Mesh") : prim) + "\" (");
    if (ai && !ai->empty()) { // the AI provenance tag (core/AiProvenance.h) as prim customData, where USD keeps such notes
        auto str = [](std::string s) { // (a plain string literal: quotes, backslashes and controls become "_", as tokens do)
            for (char& c : s)
                if (c == '"' || c == '\\' || static_cast<unsigned char>(c) < 0x20) c = '_';
            return "\"" + s + "\""; // (not quoted(): ADL on std::string would pick std::quoted here)
        };
        w.line("    customData = {");
        w.line("        dictionary sculptforge_ai = {");
        w.line("            string provider = " + str(ai->provider));
        w.line("            string model = " + str(ai->model));
        w.line("            string date = " + str(ai->date));
        w.line("            string app = " + str(ai->app));
        w.line("            string role = " + str(ai->role));
        w.line("        }");
        w.line("    }");
    }
    w.line(skinned ? "    prepend apiSchemas = [\"SkelBindingAPI\", \"MaterialBindingAPI\"]"
                   : "    prepend apiSchemas = [\"MaterialBindingAPI\"]");
    w.line(")");
    w.line("{");
    ++w.depth;
    if (!skinned) writeTransform(w, transform);
    writeExtent(w, base.bounds());
    // Quads where the mesh keeps them (Mesh::quadPartners), else triangles; UVs per face corner in the same
    // order (a quad split by a UV seam along its diagonal is written as two triangles).
    const bool uvs = hasCornerUvs(mesh);
    std::vector<glm::uvec4> faces;
    std::vector<int> counts;
    std::vector<glm::vec2> st;
    faces.reserve(mesh.triangleCount());
    std::vector<uint32_t> triFace(mesh.triangleCount(), ~0u); // the face each triangle is written in (selection sets)
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t) {
        glm::uvec4 f;
        glm::vec2 fuv[4];
        const int corners = exportFaceUv(mesh, t, f, fuv);
        if (corners == 0) continue;
        triFace[t] = uint32_t(faces.size());
        faces.push_back(f);
        counts.push_back(corners);
        if (uvs) st.insert(st.end(), fuv, fuv + corners);
    }
    w.array("int[] faceVertexCounts", counts, [&](int n) { w.s += std::to_string(n); });
    size_t face = 0;
    w.array("int[] faceVertexIndices", faces, [&](const glm::uvec4& f) {
        w.s += std::to_string(f.x) + ", " + std::to_string(f.y) + ", " + std::to_string(f.z);
        if (counts[face++] == 4) w.s += ", " + std::to_string(f.w);
    });
    w.line("rel material:binding = <" + material + ">");
    w.array("normal3f[] normals", base.normals, [&](const glm::vec3& n) { w.vec3(n); });
    w.s.pop_back();
    w.s += " (\n";
    w.line("    interpolation = \"vertex\"");
    w.line(")");
    w.array("point3f[] points", base.positions, [&](const glm::vec3& p) { w.vec3(p); });
    if (uvs) {
        w.array("texCoord2f[] primvars:st", st, [&](const glm::vec2& uv) { w.vec2(uv); });
        w.s.pop_back();
        w.s += " (\n";
        w.line("    interpolation = \"faceVarying\"");
        w.line(")");
    }
    if (mesh.hasColors() && mesh.colors.size() == mesh.vertexCount()) {
        // Vertex paint (linear, as USD expects); the material reads it through a primvar reader.
        w.array("color3f[] primvars:displayColor", mesh.colors, [&](const glm::vec3& c) { w.vec3(c); });
        w.s.pop_back();
        w.s += " (\n";
        w.line("    interpolation = \"vertex\"");
        w.line(")");
    }
    writePaintLayers(w, mesh);
    // Edge creases (#108): one two-point crease per creased edge, its sharpness as in subdivision (10 = sharp on
    // every level, USD's "infinitely sharp"). A creased mesh is a cage to subdivide, so it says which scheme.
    const std::vector<float> creases = subdivCornerCreases(mesh);
    std::vector<std::pair<glm::uvec2, float>> creased;
    for (size_t c = 0; c < creases.size() && creases.size() == mesh.triangleCount() * 3; ++c) {
        if (!(creases[c] > 0.0f)) continue;
        const glm::uvec3& t = mesh.triangles[c / 3];
        const uint32_t a = t[int(c % 3)], b = t[int((c + 1) % 3)];
        creased.push_back({glm::uvec2(std::min(a, b), std::max(a, b)), creaseSharpness(creases[c])});
    }
    std::sort(creased.begin(), creased.end(), [](const auto& x, const auto& y) {
        return x.first.x != y.first.x ? x.first.x < y.first.x : x.first.y != y.first.y ? x.first.y < y.first.y : x.second > y.second;
    });
    creased.erase(std::unique(creased.begin(), creased.end(), [](const auto& x, const auto& y) { return x.first == y.first; }),
                  creased.end());
    if (!creased.empty()) {
        w.array("int[] creaseIndices", creased, [&](const auto& e) {
            w.s += std::to_string(e.first.x) + ", " + std::to_string(e.first.y);
        });
        w.array("int[] creaseLengths", creased, [&](const auto&) { w.s += "2"; });
        w.array("float[] creaseSharpnesses", creased, [&](const auto& e) { w.num(e.second); });
    }
    w.line(std::string("uniform token subdivisionScheme = \"") +
           (creased.empty() ? "none" : mesh.hasQuads() ? "catmullClark" : "loop") + "\"");
    writeSelectionSets(w, mesh, triFace, faces.size());
    if (skinned) {
        w.array("uniform token[] skel:blendShapes", tokenNames, [&](const std::string& n) { w.s += quoted(n); });
        w.array("rel skel:blendShapeTargets", shapeNames, [&](const std::string& n) { w.s += "<" + meshPath + "/" + n + ">"; });
        w.line("rel skel:skeleton = </" + root + "/" + prim + "/Skel>");
        for (size_t k = 0; k < mesh.layers.size(); ++k) {
            // Sparse: only the points the layer actually moves.
            std::vector<uint32_t> idx;
            const auto& d = mesh.layers[k].delta;
            for (uint32_t v = 0; v < d.size(); ++v)
                if (d[v] != glm::vec3(0.0f)) idx.push_back(v);
            if (idx.empty()) idx.push_back(0);
            w.s += '\n';
            w.open("def BlendShape \"" + shapeNames[k] + "\"");
            w.array("uniform vector3f[] offsets", idx, [&](uint32_t v) { w.vec3(d[v]); });
            w.array("uniform int[] pointIndices", idx, [&](uint32_t v) { w.s += std::to_string(v); });
            w.close();
        }
    }
    w.close();

    if (skinned) {
        // A joint-less skeleton is how UsdSkel drives pure blend-shape rigs.
        w.s += '\n';
        w.line("def Skeleton \"Skel\" (");
        w.line("    prepend apiSchemas = [\"SkelBindingAPI\"]");
        w.line(")");
        w.line("{");
        ++w.depth;
        w.line("uniform matrix4d[] bindTransforms = []");
        w.line("uniform token[] joints = []");
        w.line("uniform matrix4d[] restTransforms = []");
        w.line("rel skel:animationSource = </" + root + "/" + prim + "/Skel/Weights>");
        w.s += '\n';
        w.open("def SkelAnimation \"Weights\"");
        w.array("uniform token[] blendShapes", tokenNames, [&](const std::string& n) { w.s += quoted(n); });
        w.array("float[] blendShapeWeights", mesh.layers, [&](const SculptLayer& l) { w.num(l.weight); });
        if (animation && !animation->empty()) {
            // Keys for the shapes the animation names (the rest at their current weight), at time codes in frames.
            std::vector<int> channelOf;
            bool any = false;
            for (const auto& l : mesh.layers) {
                channelOf.push_back(animation->channel(l.name));
                any |= channelOf.back() >= 0;
            }
            if (any) {
                w.line("float[] blendShapeWeights.timeSamples = {");
                ++w.depth;
                for (size_t k = 0; k < animation->times.size(); ++k) {
                    w.indent();
                    w.num(std::round(animation->times[k] * animation->fps * 1000.0f) / 1000.0f);
                    w.s += ": [";
                    for (size_t i = 0; i < channelOf.size(); ++i) {
                        if (i) w.s += ", ";
                        w.num(channelOf[i] >= 0 ? animation->value(k, size_t(channelOf[i])) : mesh.layers[i].weight);
                    }
                    w.s += "],\n";
                }
                --w.depth;
                w.line("}");
            }
        }
        w.close();
        w.close();
        w.close();
    }
}

void writeSplats(Writer& w, const SplatCloud& c) {
    w.open("def ParticleField3DGaussianSplat \"Splats\""); // fixed name: never collides with the mesh prims
    AABB local;
    for (const auto& p : c.positions) local.expand(p);
    writeExtent(w, local);
    w.array("float[] opacities", c.opacities, [&](float o) { w.num(o); });
    w.array("quatf[] orientations", c.rotations, [&](const glm::quat& q) { w.quat(q); });
    w.array("point3f[] positions", c.positions, [&](const glm::vec3& p) { w.vec3(p); });
    w.line("uniform token projectionModeHint = \"perspective\"");
    w.array("float3[] radiance:sphericalHarmonicsCoefficients", c.sh, [&](const glm::vec3& v) { w.vec3(v); });
    w.line("uniform int radiance:sphericalHarmonicsDegree = " + std::to_string(c.shDegree));
    w.array("float3[] scales", c.scales, [&](const glm::vec3& v) { w.vec3(v); });
    w.line("uniform token sortingModeHint = \"zDepth\"");
    writeTransform(w, c.transform);
    w.close();
}

// A glass Part's look on a UsdPreviewSurface (core/PartGlass.h): its index of refraction as `ior`, and the roughness.
// Opacity stays 1 on purpose: UsdPreviewSurface's `opacity` is a cut-out (1 - transmission would make the Part fade,
// not refract), and `opacityThreshold` / `opacityMode` differ per renderer. The outside renderer's own glass, set from
// `ior` on this material, is the full answer (docs/guide/parts.md, "Glass, water and diamond": per renderer).
void writeGlassInputs(Writer& w, const PartGlass& g) {
    if (!g.active()) return;
    w.indent();
    w.s += "float inputs:ior = ";
    w.num(g.ior);
    w.s += "\n";
    w.indent();
    w.s += "float inputs:roughness = ";
    w.num(std::max(g.roughness, 0.02f));
    w.s += "\n";
    w.line("# SculptForge glass: transmission " + std::to_string(g.transmission).substr(0, 4) +
           ", opacity left at 1 (a cut-out, not glass); set your renderer's transmission from ior");
}

// A UsdPreviewSurface clay material; `painted` reads the vertex paint primvar for its colour; `glass` (a Part's own
// material) adds its index of refraction.
void writeMaterial(Writer& w, const std::string& path, const std::string& name, bool painted, const PartGlass& glass = PartGlass()) {
    w.open("def Material " + quoted(name));
    w.line("token outputs:surface.connect = <" + path + "/PreviewSurface.outputs:surface>");
    w.s += '\n';
    w.open("def Shader \"PreviewSurface\"");
    w.line("uniform token info:id = \"UsdPreviewSurface\"");
    if (painted) w.line("color3f inputs:diffuseColor.connect = <" + path + "/VertexPaint.outputs:result>");
    else w.line("color3f inputs:diffuseColor = " + std::string(glass.active() ? "(1, 1, 1)" : "(0.72, 0.68, 0.62)"));
    w.line("float inputs:metallic = 0");
    if (glass.active()) writeGlassInputs(w, glass);
    else w.line("float inputs:roughness = 0.65");
    w.line("token outputs:surface");
    w.close();
    if (painted) {
        w.s += '\n';
        w.open("def Shader \"VertexPaint\"");
        w.line("uniform token info:id = \"UsdPrimvarReader_float3\"");
        w.line("string inputs:varname = \"displayColor\"");
        w.line("float3 outputs:result");
        w.close();
    }
    w.close();
}

// A UsdUVTexture reading `file` on the "st" primvar (raw data unless `srgb`); normal maps get scale 2, bias -1.
void writeUvTexture(Writer& w, const std::string& path, const std::string& shader, const std::string& file, bool srgb,
                    bool normal, const char* output) {
    w.s += '\n';
    w.open("def Shader " + quoted(shader));
    w.line("uniform token info:id = \"UsdUVTexture\"");
    w.line("asset inputs:file = @" + file + "@");
    w.line(std::string("token inputs:sourceColorSpace = \"") + (srgb ? "sRGB" : "raw") + "\"");
    w.line("float2 inputs:st.connect = <" + path + "/TexCoords.outputs:result>");
    w.line("token inputs:wrapS = \"repeat\"");
    w.line("token inputs:wrapT = \"repeat\"");
    if (normal) {
        w.line("float4 inputs:scale = (2, 2, 2, 1)");
        w.line("float4 inputs:bias = (-1, -1, -1, 0)");
    }
    w.line(output);
    w.close();
}

// A UsdPreviewSurface whose colour is the texture `file` (an asset path) on the "st" primvar. `pbr`: material
// channel maps (slot, asset path) for its other inputs (core/MapExport.h pbrSlots).
void writeTextureMaterial(Writer& w, const std::string& path, const std::string& name, const std::string& file,
                          const std::vector<std::pair<std::string, std::string>>& pbr = {}, const PartGlass& glass = PartGlass()) {
    auto slotFile = [&](const char* slot) -> std::string {
        for (const auto& [s, f] : pbr)
            if (s == slot) return f;
        return {};
    };
    w.open("def Material " + quoted(name));
    w.line("token outputs:surface.connect = <" + path + "/PreviewSurface.outputs:surface>");
    w.s += '\n';
    w.open("def Shader \"PreviewSurface\"");
    w.line("uniform token info:id = \"UsdPreviewSurface\"");
    w.line("color3f inputs:diffuseColor.connect = <" + path + "/Texture.outputs:rgb>");
    if (!slotFile("metallic").empty()) w.line("float inputs:metallic.connect = <" + path + "/MetallicTexture.outputs:r>");
    else w.line("float inputs:metallic = 0");
    if (!slotFile("roughness").empty()) w.line("float inputs:roughness.connect = <" + path + "/RoughnessTexture.outputs:r>");
    else if (glass.active()) writeGlassInputs(w, glass);
    else w.line("float inputs:roughness = 0.65");
    if (!slotFile("normal").empty()) w.line("normal3f inputs:normal.connect = <" + path + "/NormalTexture.outputs:rgb>");
    if (!slotFile("occlusion").empty()) w.line("float inputs:occlusion.connect = <" + path + "/OcclusionTexture.outputs:r>");
    if (!slotFile("emissive").empty()) w.line("color3f inputs:emissiveColor.connect = <" + path + "/EmissiveTexture.outputs:rgb>");
    if (!slotFile("opacity").empty()) w.line("float inputs:opacity.connect = <" + path + "/OpacityTexture.outputs:r>");
    w.line("token outputs:surface");
    w.close();
    if (!slotFile("metallic").empty()) writeUvTexture(w, path, "MetallicTexture", slotFile("metallic"), false, false, "float outputs:r");
    if (!slotFile("roughness").empty()) writeUvTexture(w, path, "RoughnessTexture", slotFile("roughness"), false, false, "float outputs:r");
    if (!slotFile("normal").empty()) writeUvTexture(w, path, "NormalTexture", slotFile("normal"), false, true, "float3 outputs:rgb");
    if (!slotFile("occlusion").empty()) writeUvTexture(w, path, "OcclusionTexture", slotFile("occlusion"), false, false, "float outputs:r");
    if (!slotFile("emissive").empty()) writeUvTexture(w, path, "EmissiveTexture", slotFile("emissive"), true, false, "float3 outputs:rgb");
    if (!slotFile("opacity").empty()) writeUvTexture(w, path, "OpacityTexture", slotFile("opacity"), false, false, "float outputs:r");
    w.s += '\n';
    w.open("def Shader \"Texture\"");
    w.line("uniform token info:id = \"UsdUVTexture\"");
    w.line("asset inputs:file = @" + file + "@");
    w.line("token inputs:sourceColorSpace = \"sRGB\"");
    w.line("float2 inputs:st.connect = <" + path + "/TexCoords.outputs:result>");
    w.line("token inputs:wrapS = \"repeat\"");
    w.line("token inputs:wrapT = \"repeat\"");
    w.line("float3 outputs:rgb");
    w.close();
    w.s += '\n';
    w.open("def Shader \"TexCoords\"");
    w.line("uniform token info:id = \"UsdPrimvarReader_float2\"");
    w.line("string inputs:varname = \"st\"");
    w.line("float2 outputs:result");
    w.close();
    w.close();
}

// `textures`: per mesh, the PNG asset path its material reads ("" = no texture). `pbr`: per mesh, its material
// channel maps (slot, asset path).
std::string buildUsda(const std::vector<MeshObjectRef>& meshes, const std::vector<std::string>& textures,
                      const SplatCloud* splats, const std::string& name, const MorphAnimation* animation,
                      const std::vector<std::vector<std::pair<std::string, std::string>>>& pbr) {
    const std::string root = usdIdentifier(name.empty() ? "Sculpt" : name);
    // Textured meshes bind a material of their own. Of the others, vertex painted ones bind a material that
    // reads their colours; with a mix, plain ones bind "Clay".
    size_t painted = 0, plain = 0;
    for (size_t i = 0; i < meshes.size(); ++i) {
        if (!textures[i].empty() || meshes[i].glass.active()) continue; // (a glass Part binds its own material)
        ++plain;
        painted += meshes[i].mesh->hasColors();
    }
    const bool mixed = painted && painted < plain;
    const std::string clay = "/" + root + "/Materials/Clay", paintedClay = "/" + root + "/Materials/PaintedClay";
    Writer w;
    w.line("#usda 1.0");
    w.line("(");
    w.line("    defaultPrim = " + quoted(root));
    w.line("    doc = \"Created with SculptForge\"");
    w.line("    metersPerUnit = 1");
    w.line("    upAxis = \"Y\"");
    if (animation && !animation->empty()) {
        w.indent();
        w.s += "    startTimeCode = 0\n";
        w.indent();
        w.s += "    endTimeCode = ";
        w.num(std::round(animation->duration() * animation->fps * 1000.0f) / 1000.0f);
        w.s += "\n";
        w.indent();
        w.s += "    timeCodesPerSecond = ";
        w.num(animation->fps);
        w.s += "\n";
        w.indent();
        w.s += "    framesPerSecond = ";
        w.num(animation->fps);
        w.s += "\n";
    }
    w.line(")");
    w.s += '\n';
    w.line("def Xform " + quoted(root) + " (");
    w.line("    kind = \"component\"");
    w.line(")");
    w.line("{");
    ++w.depth;
    if (!meshes.empty()) {
        // One prim per object: "Sculpt" for a single one, else valid unique names from the objects.
        std::set<std::string> used = {"Materials", "Splats"};
        std::vector<std::pair<std::string, std::string>> textured; // material name, texture
        std::vector<size_t> texturedMesh;                         // which mesh each textured material is for
        std::vector<std::string> prims;                           // by mesh
        for (size_t i = 0; i < meshes.size(); ++i) {
            const MeshObjectRef& m = meshes[i];
            std::string prim = "Sculpt";
            if (meshes.size() > 1) {
                const std::string base = usdIdentifier(m.name.empty() ? "Mesh" : m.name);
                prim = base;
                for (int k = 2; used.count(prim); ++k) prim = base + "_" + std::to_string(k);
            }
            used.insert(prim);
            prims.push_back(prim);
            // A linked copy (#94): an instanceable prim referencing the first one's (its mesh, material and
            // blend shapes), placed by its own transform. Readers that instance load the mesh once.
            if (m.instanceOf >= 0 && size_t(m.instanceOf) < i) {
                w.line("def \"" + prim + "\" (");
                w.line("    instanceable = true");
                w.line("    prepend references = </" + root + "/" + prims[size_t(m.instanceOf)] + ">");
                w.line(")");
                w.line("{");
                ++w.depth;
                writeTransform(w, m.transform, true); // (always: else the referenced prim's own would apply)
                w.close();
                w.s += '\n';
                continue;
            }
            std::string material = mixed && m.mesh->hasColors() ? paintedClay : clay;
            if (!textures[i].empty() || m.glass.active()) { // (a glass Part's material is its own: its ior)
                textured.push_back({prim + "_Material", textures[i]});
                texturedMesh.push_back(i);
                material = "/" + root + "/Materials/" + textured.back().first;
            }
            writeMesh(w, *m.mesh, root, prim, material, animation, m.transform, m.ai.empty() ? nullptr : &m.ai);
            w.s += '\n';
        }
        w.open("def Scope \"Materials\"");
        if (plain) writeMaterial(w, clay, "Clay", painted && !mixed);
        if (mixed) {
            w.s += '\n';
            writeMaterial(w, paintedClay, "PaintedClay", true);
        }
        for (size_t k = 0; k < textured.size(); ++k) {
            if (plain || k) w.s += '\n';
            const MeshObjectRef& m = meshes[texturedMesh[k]];
            if (textured[k].second.empty()) // a glass Part without a texture: clay (or its vertex paint) with the glass inputs
                writeMaterial(w, "/" + root + "/Materials/" + textured[k].first, textured[k].first, m.mesh->hasColors(), m.glass);
            else
                writeTextureMaterial(w, "/" + root + "/Materials/" + textured[k].first, textured[k].first, textured[k].second,
                                     texturedMesh[k] < pbr.size() ? pbr[texturedMesh[k]] : std::vector<std::pair<std::string, std::string>>{}, m.glass);
        }
        w.close();
    }
    if (splats && !splats->empty()) {
        if (!meshes.empty()) w.s += '\n';
        writeSplats(w, *splats);
    }
    w.close();
    return w.s;
}

// ---------------------------------------------------------------- reading

struct Token {
    enum Kind { Ident, Number, String, Path, Asset, Punct, End } kind = End;
    std::string_view text;
    double number = 0.0;
};

class Lexer {
public:
    explicit Lexer(const std::string& src) : s_(src) {}

    Token next() {
        skipSpace();
        Token t;
        if (pos_ >= s_.size()) return t;
        const char c = s_[pos_];
        const size_t start = pos_;
        if (c == '"' || c == '\'') {
            const bool triple = s_.compare(pos_, 3, std::string(3, c)) == 0;
            pos_ += triple ? 3 : 1;
            while (pos_ < s_.size()) {
                if (s_[pos_] == '\\') {
                    pos_ += 2;
                    continue;
                }
                if (triple ? s_.compare(pos_, 3, std::string(3, c)) == 0 : s_[pos_] == c) break;
                ++pos_;
            }
            const size_t q = triple ? 3 : 1;
            t = {Token::String, std::string_view(s_).substr(start + q, std::min(pos_, s_.size()) - start - q)};
            pos_ = std::min(s_.size(), pos_ + q);
            return t;
        }
        if (c == '<') {
            const size_t end = s_.find('>', pos_);
            pos_ = end == std::string::npos ? s_.size() : end + 1;
            return {Token::Path, std::string_view(s_).substr(start + 1, pos_ - start - 2)};
        }
        if (c == '@') {
            const bool triple = s_.compare(pos_, 3, "@@@") == 0;
            const size_t end = s_.find(triple ? "@@@" : "@", pos_ + (triple ? 3 : 1));
            pos_ = end == std::string::npos ? s_.size() : end + (triple ? 3 : 1);
            return {Token::Asset, std::string_view(s_).substr(start, pos_ - start)};
        }
        if (std::isdigit(static_cast<unsigned char>(c)) ||
            ((c == '-' || c == '+' || c == '.') && pos_ + 1 < s_.size() &&
             (std::isdigit(static_cast<unsigned char>(s_[pos_ + 1])) || s_[pos_ + 1] == '.'))) {
            char* end = nullptr;
            t.number = std::strtod(s_.c_str() + pos_, &end);
            pos_ = size_t(end - s_.c_str());
            if (pos_ == start) ++pos_;
            t.kind = Token::Number;
            t.text = std::string_view(s_).substr(start, pos_ - start);
            return t;
        }
        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_' || c == '-') {
            ++pos_;
            while (pos_ < s_.size()) {
                const char d = s_[pos_];
                if (std::isalnum(static_cast<unsigned char>(d)) || d == '_' || d == ':' || d == '.') ++pos_;
                else break;
            }
            t = {Token::Ident, std::string_view(s_).substr(start, pos_ - start)};
            if (t.text == "inf" || t.text == "-inf" || t.text == "nan") {
                t.kind = Token::Number;
                t.number = t.text == "-inf" ? -HUGE_VAL : t.text == "inf" ? HUGE_VAL : 0.0;
            }
            return t;
        }
        ++pos_;
        return {Token::Punct, std::string_view(s_).substr(start, 1)};
    }

private:
    void skipSpace() {
        while (pos_ < s_.size()) {
            if (std::isspace(static_cast<unsigned char>(s_[pos_]))) ++pos_;
            else if (s_[pos_] == '#') {
                while (pos_ < s_.size() && s_[pos_] != '\n') ++pos_;
            } else break;
        }
    }
    const std::string& s_;
    size_t pos_ = 0;
};

struct Value {
    std::vector<double> nums;
    std::vector<std::string> strs;
    std::string type;          // declared type without "[]" ("texCoord2f", "point3f"...)
    std::string interpolation; // primvar metadata ("faceVarying", "vertex"...), if any
    double elementSize = 0.0;  // primvar metadata (values per element, UsdSkel's joint influences), 0 = not given
};

struct Prim {
    std::string type, path;
    std::string reference; // an internal reference's target path (metadata `references = </path>`)
    bool abstract = false;
    int parent = -1;
    std::map<std::string, Value> attrs;
    const Value* get(const std::string& n) const {
        auto it = attrs.find(n);
        return it == attrs.end() ? nullptr : &it->second;
    }
};

class Parser {
public:
    explicit Parser(const std::string& text) : lex_(text) { advance(); }

    std::vector<Prim> prims;
    std::string upAxis = "Y";
    double metersPerUnit = 1.0; // the stage's unit (0.01: centimetres, as Maya and Houdini often write)
    std::string error;

    bool parse() {
        if (isPunct("(")) parseLayerMetadata();
        while (tok_.kind != Token::End) {
            if (!parsePrim(-1, "")) return false;
        }
        return true;
    }

private:
    Lexer lex_;
    Token tok_;
    int guard_ = 0;

    void advance() { tok_ = lex_.next(); }
    bool isPunct(const char* p) const { return tok_.kind == Token::Punct && tok_.text == p; }
    bool isIdent(std::string_view s) const { return tok_.kind == Token::Ident && tok_.text == s; }
    bool fail(const std::string& msg) {
        if (error.empty()) error = msg;
        return false;
    }
    bool expect(const char* p) {
        if (!isPunct(p)) return fail(std::string("USD syntax error: expected '") + p + "' near '" + std::string(tok_.text) + "'");
        advance();
        return true;
    }

    void skipBalanced() { // at an opening bracket
        int level = 0;
        do {
            if (tok_.kind == Token::End) return;
            if (isPunct("(") || isPunct("[") || isPunct("{")) ++level;
            else if (isPunct(")") || isPunct("]") || isPunct("}")) --level;
            advance();
        } while (level > 0);
    }

    // A prim's metadata: only an internal reference is kept (`[prepend] references = </path>` or `[</path>]`).
    void parsePrimMetadata(Prim& prim) {
        advance();
        while (tok_.kind != Token::End && !isPunct(")")) {
            if (isIdent("references")) {
                advance();
                if (isPunct("=")) advance();
                if (isPunct("[")) {
                    advance();
                    if (tok_.kind == Token::Path) prim.reference = std::string(tok_.text);
                    while (tok_.kind != Token::End && !isPunct("]")) advance();
                    advance();
                } else {
                    if (tok_.kind == Token::Path) prim.reference = std::string(tok_.text);
                    advance();
                }
            } else if (isPunct("(") || isPunct("[") || isPunct("{")) {
                skipBalanced();
            } else {
                advance();
            }
        }
        advance(); // ')'
    }

    void parseLayerMetadata() {
        advance();
        while (tok_.kind != Token::End && !isPunct(")")) {
            if (isIdent("upAxis")) {
                advance();
                if (isPunct("=")) advance();
                if (tok_.kind == Token::String) upAxis = std::string(tok_.text);
                advance();
            } else if (isIdent("metersPerUnit")) {
                advance();
                if (isPunct("=")) advance();
                if (tok_.kind == Token::Number && tok_.number > 0.0 && std::isfinite(tok_.number)) metersPerUnit = tok_.number;
                advance();
            } else if (isPunct("(") || isPunct("[") || isPunct("{")) {
                skipBalanced();
            } else {
                advance();
            }
        }
        if (isPunct(")")) advance();
    }

    bool parseValue(Value& v) {
        if (++guard_ > 256) return fail("USD value nested too deeply");
        bool ok = true;
        if (isPunct("[") || isPunct("(")) {
            const char* close = isPunct("[") ? "]" : ")";
            advance();
            while (ok && !isPunct(close)) {
                if (tok_.kind == Token::End) {
                    ok = fail("Unterminated USD array");
                    break;
                }
                ok = parseValue(v);
                if (isPunct(",")) advance();
            }
            if (ok) advance();
        } else if (isPunct("{")) { // timeSamples: use the first sample
            advance();
            bool first = true;
            while (ok && !isPunct("}")) {
                if (tok_.kind == Token::End) {
                    ok = fail("Unterminated USD dictionary");
                    break;
                }
                advance(); // key
                if (isPunct(":")) advance();
                Value sample;
                ok = parseValue(sample);
                if (first) v = std::move(sample);
                first = false;
                if (isPunct(",")) advance();
            }
            if (ok) advance();
        } else if (tok_.kind == Token::Number) {
            v.nums.push_back(tok_.number);
            advance();
        } else if (tok_.kind == Token::Ident) {
            if (tok_.text == "true") v.nums.push_back(1.0);
            else if (tok_.text == "false") v.nums.push_back(0.0);
            else if (tok_.text != "None") v.strs.emplace_back(tok_.text);
            advance();
        } else if (tok_.kind == Token::String || tok_.kind == Token::Path || tok_.kind == Token::Asset) {
            v.strs.emplace_back(tok_.text);
            advance();
        } else {
            ok = fail("Unexpected '" + std::string(tok_.text) + "' in USD value");
        }
        --guard_;
        return ok;
    }

    bool parsePrim(int parent, const std::string& parentPath) {
        if (!(isIdent("def") || isIdent("over") || isIdent("class")))
            return fail("USD syntax error: expected a prim near '" + std::string(tok_.text) + "'");
        const bool abstract = isIdent("class") || (parent >= 0 && prims[size_t(parent)].abstract);
        advance();
        Prim prim;
        if (tok_.kind == Token::Ident) {
            prim.type = std::string(tok_.text);
            advance();
        }
        if (tok_.kind != Token::String) return fail("USD syntax error: prim without a name");
        prim.path = parentPath + "/" + std::string(tok_.text);
        prim.parent = parent;
        prim.abstract = abstract;
        advance();
        if (isPunct("(")) parsePrimMetadata(prim);
        if (!expect("{")) return false;
        const int index = int(prims.size());
        prims.push_back(std::move(prim));
        const std::string path = prims.back().path;

        while (!isPunct("}")) {
            if (tok_.kind == Token::End) return fail("Unterminated prim " + path);
            if (isIdent("def") || isIdent("over") || isIdent("class")) {
                if (!parsePrim(index, path)) return false;
                continue;
            }
            if (isIdent("variantSet")) {
                while (tok_.kind != Token::End && !isPunct("{")) advance();
                skipBalanced();
                continue;
            }
            if (!parseProperty(index)) return false;
        }
        advance();
        return true;
    }

    bool parseProperty(int primIndex) {
        static const std::set<std::string_view> qualifiers = {"custom", "uniform", "varying", "prepend", "append",
                                                              "add", "delete", "reorder", "config"};
        while (tok_.kind == Token::Ident && qualifiers.count(tok_.text)) advance();
        if (tok_.kind != Token::Ident) {
            if (isPunct(";")) {
                advance();
                return true;
            }
            return fail("USD syntax error near '" + std::string(tok_.text) + "'");
        }
        const std::string type(tok_.text);
        advance(); // type name or 'rel'
        if (isPunct("[")) {
            advance();
            if (!expect("]")) return false;
        }
        if (tok_.kind != Token::Ident) return fail("USD syntax error: property without a name");
        std::string name(tok_.text);
        advance();
        bool timeSamples = false;
        if (name.size() > 12 && name.ends_with(".timeSamples")) {
            name.resize(name.size() - 12);
            timeSamples = true;
        }
        Value* stored = nullptr;
        if (isPunct("=")) {
            advance();
            Value v;
            if (!parseValue(v)) return false;
            v.type = type;
            auto& slot = prims[size_t(primIndex)].attrs[name];
            if (timeSamples || (slot.nums.empty() && slot.strs.empty())) {
                slot = std::move(v);
                stored = &slot;
            }
        }
        if (isPunct("(")) {
            // Metadata: only a primvar's interpolation and elementSize are used.
            advance();
            int level = 1;
            while (tok_.kind != Token::End && level > 0) {
                if (level == 1 && isIdent("interpolation")) {
                    advance();
                    if (isPunct("=")) advance();
                    if (tok_.kind == Token::String && stored) stored->interpolation = std::string(tok_.text);
                    if (tok_.kind != Token::End) advance();
                    continue;
                }
                if (level == 1 && isIdent("elementSize")) {
                    advance();
                    if (isPunct("=")) advance();
                    if (tok_.kind == Token::Number && stored) stored->elementSize = tok_.number;
                    if (tok_.kind != Token::End) advance();
                    continue;
                }
                if (isPunct("(") || isPunct("[") || isPunct("{")) ++level;
                else if (isPunct(")") || isPunct("]") || isPunct("}")) --level;
                advance();
            }
        }
        return true;
    }
};

// The paint layers writePaintLayers put in Mesh prim `p` (`vertices` points) into `m`, which must be empty (the object's first
// prim): Base and every layer whose primvar fits. Anything that doesn't fit leaves the mesh without a stack.
void readPaintLayers(const Prim& p, size_t vertices, Mesh& m) {
    const Value* names = p.get("sculptforge:paintLayers");
    const Value* base = p.get("primvars:sculptforge_paintBase");
    if (!names || !base || names->strs.empty() || names->strs.size() > size_t(kMaxImportPaintLayers) || base->nums.size() != vertices * 3)
        return;
    const Value* opacity = p.get("sculptforge:paintLayerOpacity");
    const Value* blend = p.get("sculptforge:paintLayerBlend");
    const Value* flags = p.get("sculptforge:paintLayerFlags");
    std::vector<PaintLayer> layers;
    for (size_t k = 0; k < names->strs.size(); ++k) {
        const Value* c = p.get("primvars:sculptforge_paint" + std::to_string(k + 1));
        if (!c || c->nums.size() != vertices * 4) return;
        PaintLayer l;
        for (size_t i = 0; i < names->strs[k].size(); ++i) { // the lexer keeps string escapes (usdQuoted wrote \" and \\)
            const std::string& n = names->strs[k];
            if (n[i] == '\\' && i + 1 < n.size()) ++i;
            l.name += n[i];
        }
        if (opacity && k < opacity->nums.size()) l.opacity = std::clamp(float(opacity->nums[k]), 0.0f, 1.0f);
        if (blend && k < blend->strs.size()) parseBlendMode(blend->strs[k], l.blend);
        const double bits = flags && k < flags->nums.size() ? flags->nums[k] : 1.0;
        const int f = bits >= 0.0 && bits < 4.0 ? int(bits) : 1; // (NaN or a huge number has no int)
        l.visible = (f & 1) != 0;
        l.locked = (f & 2) != 0;
        l.color.resize(vertices);
        l.alpha.resize(vertices);
        for (size_t v = 0; v < vertices; ++v) {
            l.color[v] = glm::vec3(float(c->nums[v * 4]), float(c->nums[v * 4 + 1]), float(c->nums[v * 4 + 2]));
            l.alpha[v] = std::clamp(float(c->nums[v * 4 + 3]), 0.0f, 1.0f);
        }
        layers.push_back(std::move(l));
    }
    m.paintBase.resize(vertices);
    for (size_t v = 0; v < vertices; ++v)
        m.paintBase[v] = glm::vec3(float(base->nums[v * 3]), float(base->nums[v * 3 + 1]), float(base->nums[v * 3 + 2]));
    m.paintLayers = std::move(layers);
}

// The selection sets writeSelectionSets put in Mesh prim `mesh` (and its GeomSubset children), as arrays for its
// `vertices` and `triangles` (`faceTris`: each face's first triangle and count). Anything that doesn't fit is
// left out.
void readSelectionSets(const std::vector<Prim>& prims, size_t mesh, size_t vertices, size_t triangles,
                       const std::vector<glm::uvec2>& faceTris, std::vector<std::pair<std::string, SelectionSetData>>& out) {
    const Prim& p = prims[mesh];
    const Value* names = p.get("sculptforge:selectionSets");
    const Value* channelList = p.get("sculptforge:selectionSetChannels");
    if (!names || !channelList || names->strs.size() != channelList->strs.size()) return;
    for (size_t k = 0; k < names->strs.size() && k < 100000; ++k) {
        uint32_t channels = 0;
        std::string error;
        if (!parseSetChannels(channelList->strs[k], channels, error)) continue;
        channels &= kSetMask | kSetPaint | kSetVisibility | kSetFaceGroups;
        const std::string base = "sculptforge_set" + std::to_string(k);
        SelectionSetData d;
        d.channels = channels;
        if (channels & kSetMask) {
            const Value* v = p.get("primvars:" + base + "_mask");
            if (!v || v->nums.size() != vertices) continue;
            d.mask.assign(v->nums.begin(), v->nums.end());
        }
        if (channels & kSetPaint) {
            const Value* v = p.get("primvars:" + base + "_color");
            if (!v || v->nums.size() != vertices * 3) continue;
            d.colors.resize(vertices);
            for (size_t i = 0; i < vertices; ++i)
                d.colors[i] = glm::vec3(float(v->nums[i * 3]), float(v->nums[i * 3 + 1]), float(v->nums[i * 3 + 2]));
        }
        if (channels & kSetVisibility) d.hidden.assign(triangles, 1);
        if (channels & kSetFaceGroups) d.facegroups.assign(triangles, 0u);
        bool visibleFound = false;
        for (const Prim& c : prims) {
            if (c.parent != int(mesh) || c.type != "GeomSubset") continue;
            const std::string name = c.path.substr(c.path.rfind('/') + 1);
            if (name.rfind(base + "_", 0) != 0) continue;
            const std::string rest = name.substr(base.size() + 1);
            const bool visible = rest == "visible";
            const bool group = rest.rfind("group", 0) == 0 && rest.size() > 5 && rest.size() < 16 &&
                               std::all_of(rest.begin() + 5, rest.end(), [](char ch) { return ch >= '0' && ch <= '9'; });
            if ((!visible || !(channels & kSetVisibility)) && (!group || !(channels & kSetFaceGroups))) continue;
            const uint32_t id = group ? uint32_t(std::min<unsigned long long>(std::stoull(rest.substr(5)), 0xFFFFFFFFull)) : 0u;
            visibleFound |= visible;
            if (const Value* idx = c.get("indices"))
                for (double f : idx->nums) {
                    if (f < 0 || f >= double(faceTris.size())) continue;
                    const glm::uvec2 ft = faceTris[size_t(f)];
                    for (uint32_t t = ft.x; t < ft.x + ft.y && t < triangles; ++t) {
                        if (visible) d.hidden[t] = 0;
                        else d.facegroups[t] = id;
                    }
                }
        }
        if ((channels & kSetVisibility) && !visibleFound) continue;
        out.emplace_back(names->strs[k], std::move(d));
    }
}

glm::mat4 axisRotation(char axis, float degrees) {
    const glm::vec3 a = axis == 'X' ? glm::vec3(1, 0, 0) : axis == 'Y' ? glm::vec3(0, 1, 0) : glm::vec3(0, 0, 1);
    return glm::rotate(glm::mat4(1.0f), glm::radians(degrees), a);
}

// Local transform from xformOpOrder (first op is outermost).
glm::mat4 localTransform(const Prim& p, bool& resetsStack) {
    resetsStack = false;
    glm::mat4 m(1.0f);
    const Value* order = p.get("xformOpOrder");
    if (!order) return m;
    for (std::string op : order->strs) {
        if (op == "!resetXformStack!") {
            resetsStack = true;
            m = glm::mat4(1.0f);
            continue;
        }
        bool invert = false;
        if (op.rfind("!invert!", 0) == 0) {
            invert = true;
            op = op.substr(8);
        }
        const Value* v = p.get(op);
        std::vector<double> n = v ? v->nums : std::vector<double>();
        const std::string kind = op.substr(0, op.find(':', 8)); // "xformOp:translate" without its suffix
        glm::mat4 x(1.0f);
        if (kind == "xformOp:translate" && n.size() >= 3) x = glm::translate(x, glm::vec3(n[0], n[1], n[2]));
        else if (kind == "xformOp:scale" && n.size() >= 3) x = glm::scale(x, glm::vec3(n[0], n[1], n[2]));
        else if (kind == "xformOp:scale" && n.size() == 1) x = glm::scale(x, glm::vec3(float(n[0])));
        else if (kind == "xformOp:orient" && n.size() >= 4)
            x = glm::mat4_cast(glm::normalize(glm::quat(float(n[0]), float(n[1]), float(n[2]), float(n[3]))));
        else if (kind == "xformOp:transform" && n.size() >= 16) {
            for (int i = 0; i < 16; ++i) glm::value_ptr(x)[i] = float(n[size_t(i)]);
        } else if (kind.rfind("xformOp:rotate", 0) == 0 && !n.empty()) {
            const std::string axes = kind.substr(14); // "X", "XYZ", "ZXY"...
            if (axes.size() == 1) x = axisRotation(axes[0], float(n[0]));
            else if (axes.size() == 3 && n.size() >= 3)
                for (int k = 2; k >= 0; --k) // first listed axis is applied first
                    x = x * axisRotation(axes[size_t(k)], float(n[size_t(axes[size_t(k)] - 'X')]));
        }
        m = m * (invert ? glm::inverse(x) : x);
    }
    return m;
}

std::vector<glm::vec3> vec3s(const Value* v) {
    std::vector<glm::vec3> out;
    if (!v) return out;
    out.reserve(v->nums.size() / 3);
    for (size_t i = 0; i + 2 < v->nums.size(); i += 3)
        out.emplace_back(float(v->nums[i]), float(v->nums[i + 1]), float(v->nums[i + 2]));
    return out;
}

// A point index from a USD array, or `size` when it is negative, fractional junk or too large.
size_t indexValue(double v, size_t size) { return v >= 0.0 && v < double(size) ? size_t(v) : size; }

// The SkelAnimation driving a mesh: skel:skeleton on the mesh or an ancestor, then its animationSource.
const Prim* skelAnimation(const std::vector<Prim>& prims, const std::map<std::string, size_t>& byPath, size_t mesh) {
    for (int i = int(mesh); i >= 0; i = prims[size_t(i)].parent) {
        const Value* skel = prims[size_t(i)].get("skel:skeleton");
        if (!skel || skel->strs.empty()) continue;
        auto s = byPath.find(skel->strs[0]);
        if (s == byPath.end()) return nullptr;
        const Value* anim = prims[s->second].get("skel:animationSource");
        if (!anim || anim->strs.empty()) return nullptr;
        auto a = byPath.find(anim->strs[0]);
        return a == byPath.end() ? nullptr : &prims[a->second];
    }
    return nullptr;
}

// Internal references (SculptForge writes linked copies, #94, as instanceable prims referencing the first one): a
// referencing prim gets the referenced prim's type, properties (its own win) and children, with paths inside it
// moved under the referencing prim. One level; a reference to itself, an ancestor or a descendant is ignored.
// Edge creases (creaseIndices: chains of points, creaseLengths: points per chain, creaseSharpnesses: one per
// chain or one per edge) onto the corners of the prim's triangles (from `firstTri`, points from `baseIndex`) as
// Mesh::creases. Imported files are untrusted: all or nothing per prim. Every length a whole number >= 2, their
// sum exactly the index count (summed with a bound, so it can't overflow), every index a whole number < `points`,
// a sharpness per chain or per edge and each finite (clamped to 0..10, USD's "infinitely sharp"), and at most
// kMaxCreaseIndices indices. Anything else skips the prim's creases and returns why (the import goes on);
// edges named twice keep the sharper value, edges the faces don't have are ignored.
constexpr size_t kMaxCreaseIndices = size_t(1) << 26; // 64M points of crease chains: far beyond any real cage
std::string readCreases(const Prim& p, size_t points, uint32_t baseIndex, size_t firstTri, Mesh& m) {
    const Value* idx = p.get("creaseIndices");
    const Value* len = p.get("creaseLengths");
    const Value* sh = p.get("creaseSharpnesses");
    if (!idx && !len && !sh) return {};
    const std::string head = "Edge creases of " + p.path + " skipped: ";
    if (!idx || !len || !sh) return head + "creaseIndices, creaseLengths and creaseSharpnesses must all be given";
    if (idx->nums.empty() && len->nums.empty() && sh->nums.empty()) return {};
    const size_t ni = idx->nums.size(), nl = len->nums.size(), ns = sh->nums.size();
    if (ni > kMaxCreaseIndices || ni > points * 16 + 16) return head + "too many crease indices";
    auto whole = [](double v, double limit) { return std::isfinite(v) && v >= 0.0 && v < limit && v == std::floor(v); };
    size_t sum = 0, edges = 0;
    for (double l : len->nums) {
        if (!whole(l, double(ni) + 1.0) || l < 2.0) return head + "a crease length is not a whole number of at least 2";
        if (size_t(l) > ni - std::min(sum, ni)) return head + "creaseLengths add up to more than creaseIndices";
        sum += size_t(l);
        edges += size_t(l) - 1;
    }
    if (sum != ni) return head + "creaseLengths don't add up to the number of creaseIndices";
    if (ns != nl && ns != edges) return head + "creaseSharpnesses needs one value per crease or per crease edge";
    for (double v : idx->nums)
        if (!whole(v, double(points))) return head + "a crease index is out of range";
    for (double s : sh->nums)
        if (!std::isfinite(s)) return head + "a crease sharpness is not a finite number";
    const bool perEdge = ns == edges && ns != nl;
    std::unordered_map<uint64_t, float> crease; // (a << 32 | b), a < b, offset by baseIndex: the crease value
    size_t cursor = 0, edge = 0;
    for (size_t c = 0; c < nl; ++c) {
        const size_t n = size_t(len->nums[c]);
        for (size_t k = 0; k + 1 < n; ++k, ++edge) {
            const float s = float(std::clamp(perEdge ? sh->nums[edge] : sh->nums[c], 0.0, 10.0));
            const uint64_t a = uint64_t(idx->nums[cursor + k]), b = uint64_t(idx->nums[cursor + k + 1]);
            if (a == b || s <= 0.0f) continue;
            float& v = crease[(baseIndex + std::min(a, b)) << 32 | (baseIndex + std::max(a, b))];
            v = std::max(v, sharpnessCrease(s));
        }
        cursor += n;
    }
    if (crease.empty()) return {};
    for (size_t t = firstTri; t < m.triangles.size(); ++t)
        for (int k = 0; k < 3; ++k) {
            const uint64_t a = m.triangles[t][k], b = m.triangles[t][(k + 1) % 3];
            const auto it = crease.find(std::min(a, b) << 32 | std::max(a, b));
            if (it == crease.end()) continue;
            m.creases.resize(m.triangles.size() * 3, 0.0f);
            m.creases[t * 3 + size_t(k)] = it->second;
        }
    return {};
}

void expandInternalReferences(std::vector<Prim>& prims, std::map<std::string, size_t>& byPath) {
    const size_t original = prims.size();
    for (size_t i = 0; i < original; ++i) {
        if (prims[i].reference.empty()) continue;
        const auto it = byPath.find(prims[i].reference);
        if (it == byPath.end() || it->second >= original) continue;
        const size_t r = it->second;
        const std::string from = prims[r].path, to = prims[i].path;
        if (from == to || to.rfind(from + "/", 0) == 0 || from.rfind(to + "/", 0) == 0) continue;
        auto moved = [&](Value v) {
            for (auto& s : v.strs)
                if (s == from || s.rfind(from + "/", 0) == 0) s = to + s.substr(from.size());
            return v;
        };
        if (prims[i].type.empty()) prims[i].type = prims[r].type;
        for (const auto& [name, value] : prims[r].attrs) prims[i].attrs.try_emplace(name, moved(value));
        std::map<size_t, size_t> cloneOf{{r, i}}; // referenced prim -> its copy
        for (size_t q = r + 1; q < original && prims[q].path.rfind(from + "/", 0) == 0; ++q) {
            const auto parent = cloneOf.find(size_t(prims[q].parent));
            if (parent == cloneOf.end()) continue;
            Prim c;
            c.type = prims[q].type;
            c.path = to + prims[q].path.substr(from.size());
            c.abstract = prims[q].abstract || prims[i].abstract;
            c.parent = int(parent->second);
            for (const auto& [name, value] : prims[q].attrs) c.attrs.emplace(name, moved(value));
            if (byPath.count(c.path)) continue; // (the referencing prim has a child of that name already)
            cloneOf[q] = prims.size();
            byPath[c.path] = prims.size();
            prims.push_back(std::move(c));
        }
    }
}

// ---- UsdSkel (core/Skeleton.h): Skeleton prims and the skin bindings of Mesh prims. Imported files are untrusted:
// every count and index is checked before it is used, and anything that doesn't hold up skips that skeleton or that
// mesh's binding (with a warning) while the mesh itself still imports.
constexpr size_t kMaxSkeletons = 64;      // per file
constexpr size_t kMaxJointDepth = 256;    // joints along one path
constexpr size_t kMaxElementSize = 16;    // influences per point in the file
constexpr double kMaxMatrixValue = 1e7;

struct FileSkeleton {
    std::string name;
    std::vector<SkelJoint> joints; // bind in the skeleton's space (the file's matrices), rest relative to the parent
    std::unordered_map<std::string, size_t> index; // joint path -> its index (built once: every bound mesh looks paths up)
    std::string problem;           // why it can't be used ("" = fine)
};

// A matrix4d (16 numbers, USD's row-vector layout) as a glm matrix: finite, every value within kMaxMatrixValue and
// invertible, else false (the caller uses the identity and says so).
bool fileMatrix(const std::vector<double>& n, size_t at, glm::mat4& out) {
    if (at > n.size() || n.size() - at < 16) return false;
    for (size_t k = 0; k < 16; ++k)
        if (!std::isfinite(n[at + k]) || std::abs(n[at + k]) > kMaxMatrixValue) return false;
    glm::dmat4 d;
    for (int k = 0; k < 16; ++k) glm::value_ptr(d)[k] = n[at + size_t(k)];
    if (!(std::abs(glm::determinant(d)) > 1e-12)) return false;
    out = glm::mat4(d);
    return true;
}

std::string lastPathElement(const std::string& p) {
    const size_t at = p.rfind('/');
    return at == std::string::npos ? p : p.substr(at + 1);
}

FileSkeleton readSkeleton(const Prim& p, std::string& warnings) {
    FileSkeleton s;
    s.name = lastPathElement(p.path);
    auto bad = [&](const std::string& why) {
        s.problem = "Skeleton " + p.path + " skipped: " + why;
        s.joints.clear();
        s.index.clear();
        return s;
    };
    const Value* joints = p.get("joints");
    if (!joints || joints->strs.empty()) return bad("it has no joints");
    const size_t n = joints->strs.size();
    if (n > kMaxJoints) return bad("more than " + std::to_string(kMaxJoints) + " joints");
    std::unordered_map<std::string, size_t>& index = s.index;
    index.reserve(n);
    s.joints.resize(n);
    for (size_t j = 0; j < n; ++j) {
        const std::string& path = joints->strs[j];
        if (path.empty() || path.size() > kMaxJointNameBytes * 4 || path.front() == '/' || path.back() == '/' ||
            path.find("//") != std::string::npos)
            return bad("joint " + std::to_string(j) + " has a malformed path");
        if (size_t(std::count(path.begin(), path.end(), '/')) >= kMaxJointDepth) return bad("a joint path is too deep");
        if (!index.emplace(path, j).second) return bad("joint " + path.substr(0, 64) + " is listed twice");
        SkelJoint& joint = s.joints[j];
        joint.path = path;
        joint.name = lastPathElement(path);
        if (joint.name.size() > kMaxJointNameBytes) return bad("a joint name is longer than 256 bytes");
        // The parent: the nearest ancestor path in the list; it must come first (a joint without one is a root).
        for (size_t cut = path.rfind('/'); cut != std::string::npos && cut > 0; cut = path.rfind('/', cut - 1)) {
            const auto it = index.find(path.substr(0, cut));
            if (it != index.end()) {
                joint.parent = int(it->second);
                break;
            }
        }
    }
    // A parent listed after its child: every path's ancestors must have been seen before it.
    for (size_t j = 0; j < n; ++j)
        for (size_t cut = s.joints[j].path.rfind('/'); cut != std::string::npos && cut > 0; cut = s.joints[j].path.rfind('/', cut - 1)) {
            const auto it = index.find(s.joints[j].path.substr(0, cut));
            if (it != index.end() && it->second > j) return bad("joint " + s.joints[j].path.substr(0, 64) + " comes before its parent");
            if (it != index.end()) break;
        }
    const Value* bind = p.get("bindTransforms");
    const Value* rest = p.get("restTransforms");
    const bool hasBind = bind && bind->nums.size() == n * 16, hasRest = rest && rest->nums.size() == n * 16;
    if (bind && !bind->nums.empty() && !hasBind) return bad("bindTransforms doesn't hold one matrix per joint");
    if (rest && !rest->nums.empty() && !hasRest) warnings += (warnings.empty() ? "" : "; ") + std::string("restTransforms of ") + p.path + " ignored (not one matrix per joint)";
    if (!hasBind && !hasRest) return bad("it has neither bindTransforms nor restTransforms");
    size_t badMatrices = 0;
    for (size_t j = 0; j < n; ++j) {
        SkelJoint& joint = s.joints[j];
        glm::mat4 m(1.0f);
        if (hasRest) {
            if (!fileMatrix(rest->nums, j * 16, m)) ++badMatrices, m = glm::mat4(1.0f);
            joint.rest = m;
        }
        if (hasBind) {
            if (!fileMatrix(bind->nums, j * 16, m)) ++badMatrices, m = glm::mat4(1.0f);
            joint.bind = m;
        } else { // the binds from the rest pose
            joint.bind = (joint.parent >= 0 ? s.joints[size_t(joint.parent)].bind : glm::mat4(1.0f)) * joint.rest;
        }
        if (!hasRest) joint.rest = joint.parent >= 0 ? glm::inverse(s.joints[size_t(joint.parent)].bind) * joint.bind : joint.bind;
    }
    if (badMatrices)
        warnings += (warnings.empty() ? "" : "; ") + std::to_string(badMatrices) + " joint matrices of " + p.path +
                    " were not finite, too large or not invertible (identity used)";
    return s;
}

// The Skeleton prim bound to Mesh prim `mesh` (skel:skeleton on it or its nearest ancestor that has one), or -1.
int boundSkeleton(const std::vector<Prim>& prims, const std::map<std::string, size_t>& byPath, size_t mesh) {
    for (int i = int(mesh); i >= 0; i = prims[size_t(i)].parent) {
        const Value* skel = prims[size_t(i)].get("skel:skeleton");
        if (!skel || skel->strs.empty()) continue;
        const auto s = byPath.find(skel->strs[0]);
        return s != byPath.end() && prims[s->second].type == "Skeleton" ? int(s->second) : -1;
    }
    return -1;
}

// The primvar `name` on the mesh, else inherited from an ancestor (UsdSkel binds whole subtrees).
const Value* inheritedPrimvar(const std::vector<Prim>& prims, size_t mesh, const std::string& name) {
    for (int i = int(mesh); i >= 0; i = prims[size_t(i)].parent)
        if (const Value* v = prims[size_t(i)].get(name)) return v;
    return nullptr;
}

// The skin of Mesh prim `mesh` with `points` points placed by `place` (its world transform, Y up) and `toScene` (file
// units to metres): the skeleton's joints in that same space and each point's influences. False (and `why`) when the
// binding can't be used.
bool readSkinBinding(const std::vector<Prim>& prims, size_t mesh, const FileSkeleton& fs, size_t points, const glm::mat4& place,
                     const glm::mat4& toScene, Skeleton& skel, SkinWeights& weights, std::string& why) {
    const Prim& p = prims[mesh];
    const Value* idx = p.get("primvars:skel:jointIndices");
    const Value* wts = p.get("primvars:skel:jointWeights");
    if (!idx || !wts) {
        why = "it has no primvars:skel:jointIndices / jointWeights";
        return false;
    }
    const double es = idx->elementSize > 0 ? idx->elementSize : wts->elementSize > 0 ? wts->elementSize : 1.0;
    if (!(es >= 1.0 && es <= double(kMaxElementSize) && es == std::floor(es)) ||
        (wts->elementSize > 0 && wts->elementSize != es) || (idx->elementSize > 0 && idx->elementSize != es)) {
        why = "elementSize must be a whole number from 1 to 16, the same on jointIndices and jointWeights";
        return false;
    }
    const size_t element = size_t(es);
    const bool constant = idx->interpolation == "constant";
    if (points > std::numeric_limits<size_t>::max() / kMaxElementSize) {
        why = "too many points";
        return false;
    }
    const size_t want = constant ? element : points * element;
    if (idx->nums.size() != want || wts->nums.size() != want) {
        why = "jointIndices and jointWeights need " + std::to_string(want) + " values (" + std::to_string(idx->nums.size()) +
              " and " + std::to_string(wts->nums.size()) + " given)";
        return false;
    }
    // skel:joints on the mesh: its own joint order, named in the skeleton's.
    const size_t joints = fs.joints.size();
    std::vector<int> map(joints);
    for (size_t j = 0; j < joints; ++j) map[j] = int(j);
    if (const Value* order = inheritedPrimvar(prims, mesh, "skel:joints"); order && !order->strs.empty()) {
        if (order->strs.size() > kMaxJoints) {
            why = "skel:joints lists too many joints";
            return false;
        }
        map.assign(order->strs.size(), -1);
        for (size_t k = 0; k < order->strs.size(); ++k) // (a hash lookup: a nested scan was 4096 x 4096 per mesh)
            if (const auto it = fs.index.find(order->strs[k]); it != fs.index.end()) map[k] = int(it->second);
    }
    std::vector<int> ji(want);
    std::vector<float> jw(want);
    for (size_t k = 0; k < want; ++k) {
        const double i = idx->nums[k], w = wts->nums[k];
        if (!std::isfinite(i) || i < 0 || i >= double(map.size()) || i != std::floor(i) || map[size_t(i)] < 0) {
            why = "a joint index is out of range";
            return false;
        }
        ji[k] = map[size_t(i)];
        jw[k] = std::isfinite(w) && w > 0.0 ? float(std::min(w, 1e6)) : 0.0f;
    }
    if (constant) { // one set of influences for every point
        ji.resize(points * element);
        jw.resize(points * element);
        for (size_t v = 1; v < points; ++v)
            for (size_t k = 0; k < element; ++k) {
                ji[v * element + k] = ji[k];
                jw[v * element + k] = jw[k];
            }
    }
    packInfluences(ji, jw, element, points, 0, weights);
    // The points are where `place` put them; the skeleton's space reaches them through the geomBindTransform.
    glm::mat4 geomBind(1.0f);
    if (const Value* g = inheritedPrimvar(prims, mesh, "primvars:skel:geomBindTransform"); g && !g->nums.empty())
        if (!fileMatrix(g->nums, 0, geomBind)) geomBind = glm::mat4(1.0f);
    const glm::mat4 skelToScene = toScene * place * glm::inverse(geomBind);
    skel.name = fs.name;
    skel.joints = fs.joints;
    for (auto& j : skel.joints) j.bind = skelToScene * j.bind;
    // (rest stays relative to the parent, apart from the roots, which take the same placement)
    for (auto& j : skel.joints)
        if (j.parent < 0) j.rest = skelToScene * j.rest;
    // Each matrix was fine on its own; placed (a zero scale on the mesh) or chained (binds from rest transforms) they
    // must still be finite and invertible, or posing would turn points into NaN.
    auto usable = [](const glm::mat4& m) {
        for (int c = 0; c < 4; ++c)
            if (!std::isfinite(m[c].x + m[c].y + m[c].z + m[c].w)) return false;
        return std::abs(double(glm::determinant(glm::dmat4(m)))) > 1e-30;
    };
    for (const auto& j : skel.joints)
        if (!usable(j.bind)) {
            why = "a joint's bind transform is not invertible where the mesh is placed";
            return false;
        }
    skel.finalize();
    for (const glm::mat4& m : skel.inverseBind)
        if (!usable(m)) {
            why = "a joint's bind transform is not invertible where the mesh is placed";
            return false;
        }
    return true;
}

// Merges every Mesh prim into one object, or (split) makes one object per prim.
bool readUsdaText(const std::string& text, bool split, std::vector<MeshObject>& outMeshes, SplatCloud& outSplats,
                  std::string& error, std::string* warnings) {
    Parser parser(text);
    if (!parser.parse()) {
        error = parser.error;
        return false;
    }
    auto& prims = parser.prims;
    std::map<std::string, size_t> byPath;
    for (size_t i = 0; i < prims.size(); ++i) byPath[prims[i].path] = i;
    expandInternalReferences(prims, byPath);

    // World transforms (parents come first in `prims`), Y up, in the stage's unit. Mesh points go to metres through
    // double (fromFileUnits), so 12.7 cm is the float nearest 0.127 m; splats take the unit in their transform.
    const glm::mat4 up = parser.upAxis == "Z" ? glm::rotate(glm::mat4(1.0f), glm::radians(-90.0f), glm::vec3(1, 0, 0))
                                              : glm::mat4(1.0f);
    const double perUnit = 1.0 / parser.metersPerUnit; // file numbers per metre
    const auto toMetres = [perUnit](glm::vec3 v) {
        return glm::vec3(fromFileUnits(v.x, perUnit), fromFileUnits(v.y, perUnit), fromFileUnits(v.z, perUnit));
    };
    std::vector<glm::mat4> world(prims.size());
    for (size_t i = 0; i < prims.size(); ++i) {
        bool reset = false;
        const glm::mat4 local = localTransform(prims[i], reset);
        world[i] = (prims[i].parent >= 0 && !reset ? world[size_t(prims[i].parent)] : up) * local;
    }

    // Skeletons (UsdSkel), read when a mesh binds one; at most kMaxSkeletons per file.
    std::map<size_t, FileSkeleton> skeletons;
    std::string skelWarnings;
    const uint64_t figureBase = (uint64_t(std::random_device{}()) << 32) ^ std::random_device{}() ^
                                uint64_t(std::chrono::steady_clock::now().time_since_epoch().count());
    auto skeletonAt = [&](size_t prim) -> const FileSkeleton* {
        auto it = skeletons.find(prim);
        if (it == skeletons.end()) {
            if (skeletons.size() >= kMaxSkeletons) return nullptr;
            it = skeletons.emplace(prim, readSkeleton(prims[prim], skelWarnings)).first;
            if (!it->second.problem.empty()) skelWarnings += (skelWarnings.empty() ? "" : "; ") + it->second.problem;
        }
        return it->second.joints.empty() ? nullptr : &it->second;
    };

    // Blend-shape weights from any SkelAnimation.
    std::map<std::string, float> weights;
    for (const auto& p : prims) {
        if (p.type != "SkelAnimation") continue;
        const Value* names = p.get("blendShapes");
        const Value* w = p.get("blendShapeWeights");
        if (!names || !w) continue;
        for (size_t k = 0; k < names->strs.size() && k < w->nums.size(); ++k)
            weights.try_emplace(names->strs[k], float(w->nums[k]));
    }

    struct Gathered {
        std::string name;
        Mesh m;
        std::vector<SculptLayer> layers;
        bool uvs = false; // some prim had UVs (Mesh::uvs holds one per corner either way until the end)
        int meshPrims = 0;
        std::vector<std::pair<std::string, SelectionSetData>> sets; // selection sets SculptForge wrote (one prim only)
        std::shared_ptr<const Skeleton> skeleton; // its skin (UsdSkel), per point of its one prim
        SkinWeights skin;
    };
    std::vector<Gathered> objects(split ? 0 : 1);
    bool splatsFound = false;
    SplatCloud cloud;

    std::vector<int> meshChildren(prims.size(), 0); // Mesh prims directly under each prim
    for (const Prim& q : prims)
        if (q.type == "Mesh" && !q.abstract && q.parent >= 0) ++meshChildren[size_t(q.parent)];
    for (size_t i = 0; i < prims.size(); ++i) {
        const Prim& p = prims[i];
        if (p.abstract) continue;
        if (p.type == "Mesh") {
            const auto pts = vec3s(p.get("points"));
            const Value* counts = p.get("faceVertexCounts");
            const Value* indices = p.get("faceVertexIndices");
            if (pts.empty() || !counts || !indices) continue;
            const Value* orient = p.get("orientation");
            const bool leftHanded = orient && !orient->strs.empty() && orient->strs[0] == "leftHanded";
            if (split) {
                // Named after the prim, or after its SkelRoot (SculptForge writes <Name>/Mesh for blend shapes).
                // (A SkelRoot holding several meshes, a rigged body and its eyes, names each after its own prim.)
                const int parent = p.parent;
                const bool onlyMesh = parent >= 0 && meshChildren[size_t(parent)] == 1;
                const Prim& named = parent >= 0 && prims[size_t(parent)].type == "SkelRoot" && onlyMesh ? prims[size_t(parent)] : p;
                objects.push_back({named.path.substr(named.path.rfind('/') + 1), {}, {}, false, 0, {}, {}, {}});
            }
            Mesh& m = objects.back().m;
            std::vector<SculptLayer>& layers = objects.back().layers;
            // Layer weights from the mesh's own SkelAnimation, else from any animation naming the shape.
            std::map<std::string, float> ownWeights;
            if (const Prim* anim = skelAnimation(prims, byPath, i)) {
                const Value* names = anim->get("blendShapes");
                const Value* w = anim->get("blendShapeWeights");
                for (size_t k = 0; names && w && k < names->strs.size() && k < w->nums.size(); ++k)
                    ownWeights.try_emplace(names->strs[k], float(w->nums[k]));
            }
            auto layerFor = [&](const std::string& name) -> SculptLayer& {
                for (auto& l : layers)
                    if (l.name == name) return l;
                auto own = ownWeights.find(name);
                auto it = weights.find(name);
                layers.push_back({name, std::vector<glm::vec3>(m.positions.size(), glm::vec3(0.0f)),
                                  own != ownWeights.end() ? own->second : it == weights.end() ? 0.0f : it->second});
                return layers.back();
            };
            const uint32_t baseIndex = uint32_t(m.positions.size());
            for (const auto& q : pts) m.positions.push_back(toMetres(glm::vec3(world[i] * glm::vec4(q, 1.0f))));
            // Texture coordinates: primvars:st, else the first texCoord2 primvar; face-varying (per face corner)
            // or per point, optionally indexed (<name>:indices).
            std::string stName = "primvars:st";
            const Value* st = p.get(stName);
            if (!st)
                for (const auto& [n, v] : p.attrs)
                    if (n.rfind("primvars:", 0) == 0 && v.type.rfind("texCoord2", 0) == 0 && !n.ends_with(":indices")) {
                        st = &v;
                        stName = n;
                        break;
                    }
            const Value* stIndices = st ? p.get(stName + ":indices") : nullptr;
            const size_t stCount = stIndices ? stIndices->nums.size() : st ? st->nums.size() / 2 : 0;
            bool perCorner = false, perPoint = false;
            if (st) {
                if (st->interpolation == "faceVarying") perCorner = stCount >= indices->nums.size();
                else if (st->interpolation == "vertex" || st->interpolation == "varying") perPoint = stCount >= pts.size();
                else if (st->interpolation.empty()) {
                    perCorner = stCount == indices->nums.size();
                    perPoint = !perCorner && stCount == pts.size();
                }
            }
            objects.back().uvs |= perCorner || perPoint;
            auto uvAt = [&](size_t corner) {
                if (!perCorner && !perPoint) return glm::vec2(0.0f);
                size_t e = perCorner ? corner : indexValue(indices->nums[corner], pts.size());
                if (stIndices) e = e < stIndices->nums.size() ? indexValue(stIndices->nums[e], st->nums.size() / 2) : st->nums.size();
                return e < st->nums.size() / 2 ? glm::vec2(float(st->nums[e * 2]), float(st->nums[e * 2 + 1])) : glm::vec2(0.0f);
            };
            size_t cursor = 0;
            const size_t firstPrimTri = m.triangles.size();
            std::vector<glm::uvec2> faceTris; // per face: its first triangle and how many (selection sets)
            for (double c : counts->nums) {
                // (by subtraction, from a bounded double: a huge count must not wrap cursor + n past the check)
                const double room = double(indices->nums.size() - cursor);
                if (std::isfinite(c) && c > room) {
                    error = "Mesh " + p.path + " has fewer indices than its face counts need";
                    return false;
                }
                const size_t n = std::isfinite(c) && c > 0.0 ? size_t(c) : 0;
                if (n > indices->nums.size() - cursor) {
                    error = "Mesh " + p.path + " has fewer indices than its face counts need";
                    return false;
                }
                const uint32_t firstTri = uint32_t(m.triangles.size());
                for (size_t k = 1; k + 1 < n; ++k) {
                    glm::uvec3 t(uint32_t(indexValue(indices->nums[cursor], pts.size())),
                                 uint32_t(indexValue(indices->nums[cursor + k], pts.size())),
                                 uint32_t(indexValue(indices->nums[cursor + k + 1], pts.size())));
                    if (t.x >= pts.size() || t.y >= pts.size() || t.z >= pts.size()) {
                        error = "Mesh " + p.path + " has a face index out of range";
                        return false;
                    }
                    glm::vec2 uv[3] = {uvAt(cursor), uvAt(cursor + k), uvAt(cursor + k + 1)};
                    if (leftHanded) {
                        std::swap(t.y, t.z);
                        std::swap(uv[1], uv[2]);
                    }
                    m.triangles.push_back(t + glm::uvec3(baseIndex));
                    m.uvs.insert(m.uvs.end(), uv, uv + 3);
                }
                if (n == 4) m.pairQuad(firstTri, firstTri + 1); // a quad stays paired (Mesh::quadPartners)
                faceTris.push_back({firstTri, uint32_t(m.triangles.size()) - firstTri});
                cursor += n;
            }
            if (std::string w = readCreases(p, pts.size(), baseIndex, firstPrimTri, m); !w.empty() && warnings)
                *warnings += (warnings->empty() ? "" : "; ") + w;
            if (m.hasCreases()) m.creases.resize(m.triangles.size() * 3, 0.0f); // (prims before or after without)
            ++objects.back().meshPrims;
            // Its skeleton and skin weights (one object per prim only: a merged mesh has no single binding).
            if (const int sk = split ? boundSkeleton(prims, byPath, i) : -1; sk >= 0) {
                if (const FileSkeleton* fs = skeletonAt(size_t(sk))) {
                    auto skel = std::make_shared<Skeleton>();
                    std::string why;
                    const glm::mat4 toScene = glm::scale(glm::mat4(1.0f), glm::vec3(float(parser.metersPerUnit)));
                    if (readSkinBinding(prims, i, *fs, pts.size(), world[i], toScene, *skel, objects.back().skin, why)) {
                        skel->figure = figureBase ^ (uint64_t(sk) + 1) * 0x9E3779B97F4A7C15ull; // (this import's skeleton prim)
                        objects.back().skeleton = std::move(skel);
                    }
                    else
                        skelWarnings += (skelWarnings.empty() ? "" : "; ") + ("Skin of " + p.path + " skipped: " + why);
                }
            }
            readSelectionSets(prims, i, pts.size(), m.triangles.size(), faceTris, objects.back().sets);
            if (objects.back().meshPrims == 1) readPaintLayers(p, pts.size(), m); // (a merge of several prims keeps only the flattened colour)
            if (m.hasQuads()) m.quadPartners.resize(m.triangles.size(), Mesh::kNoQuad);
            for (auto& l : layers) l.delta.resize(m.positions.size(), glm::vec3(0.0f));
            // Blend shapes bound to this mesh.
            const Value* names = p.get("skel:blendShapes");
            const Value* targets = p.get("skel:blendShapeTargets");
            if (names && targets) {
                const glm::mat3 linear(world[i]);
                for (size_t k = 0; k < names->strs.size() && k < targets->strs.size(); ++k) {
                    std::string target = targets->strs[k];
                    if (!target.empty() && target[0] != '/') target = p.path + "/" + target;
                    auto it = byPath.find(target);
                    if (it == byPath.end()) continue;
                    const Prim& shape = prims[it->second];
                    const auto offsets = vec3s(shape.get("offsets"));
                    const Value* pointIndices = shape.get("pointIndices");
                    SculptLayer& layer = layerFor(names->strs[k]);
                    layer.delta.resize(m.positions.size(), glm::vec3(0.0f));
                    for (size_t o = 0; o < offsets.size(); ++o) {
                        const size_t v = pointIndices ? (o < pointIndices->nums.size() ? indexValue(pointIndices->nums[o], pts.size()) : pts.size())
                                                      : o;
                        if (v < pts.size()) layer.delta[baseIndex + v] = toMetres(linear * offsets[o]);
                    }
                }
            }
        } else if ((p.type == "ParticleField3DGaussianSplat" || p.type == "ParticleField") && !splatsFound) {
            const auto pos = vec3s(p.get("positions"));
            if (pos.empty()) continue;
            const size_t n = pos.size();
            const Value* degree = p.get("radiance:sphericalHarmonicsDegree");
            int d = degree && !degree->nums.empty() ? std::clamp(int(degree->nums[0]), 0, 3) : 0;
            auto coeffs = vec3s(p.get("radiance:sphericalHarmonicsCoefficients"));
            if (coeffs.size() < n * size_t((d + 1) * (d + 1))) d = 0;
            cloud.resize(n, d);
            cloud.positions = pos;
            const size_t K = size_t(cloud.shCount());
            if (coeffs.size() >= n * K) std::copy(coeffs.begin(), coeffs.begin() + std::ptrdiff_t(n * K), cloud.sh.begin());
            const auto sc = vec3s(p.get("scales"));
            if (sc.size() >= n) std::copy(sc.begin(), sc.begin() + std::ptrdiff_t(n), cloud.scales.begin());
            if (const Value* o = p.get("opacities"); o && o->nums.size() >= n)
                for (size_t k = 0; k < n; ++k) cloud.opacities[k] = float(o->nums[k]);
            if (const Value* q = p.get("orientations"); q && q->nums.size() >= n * 4)
                for (size_t k = 0; k < n; ++k) {
                    const glm::quat r(float(q->nums[k * 4]), float(q->nums[k * 4 + 1]), float(q->nums[k * 4 + 2]),
                                      float(q->nums[k * 4 + 3]));
                    const float len = glm::length(r);
                    cloud.rotations[k] = len > 0.0f ? r / len : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
                }
            cloud.transform = glm::scale(glm::mat4(1.0f), glm::vec3(float(parser.metersPerUnit))) * world[i];
            cloud.name = p.path.substr(p.path.rfind('/') + 1);
            splatsFound = true;
        }
    }

    outMeshes.clear();
    for (auto& o : objects) {
        if (o.m.triangles.empty()) continue;
        if (!o.uvs) o.m.uvs.clear();
        for (auto& l : o.layers) l.delta.resize(o.m.positions.size(), glm::vec3(0.0f));
        if (!paintStackExportable(o.m)) { // a later prim added vertices: no stack
            std::vector<PaintLayer>().swap(o.m.paintLayers);
            std::vector<glm::vec3>().swap(o.m.paintBase);
        }
        std::vector<uint32_t> kept;
        outMeshes.push_back({o.name, weldImported(o.m, o.layers, &kept)});
        if (o.skeleton && o.meshPrims == 1 && o.skin.joints.size() == o.m.vertexCount()) {
            // Welded vertices take the influences of the point they were made from.
            auto weights = std::make_shared<SkinWeights>();
            weights->joints.reserve(kept.size());
            weights->weights.reserve(kept.size());
            for (uint32_t v : kept) {
                weights->joints.push_back(o.skin.joints[v]);
                weights->weights.push_back(o.skin.weights[v]);
            }
            auto rig = std::make_shared<SkinRig>();
            rig->skeleton = o.skeleton;
            rig->weights = std::move(weights);
            rig->pose.assign(o.skeleton->joints.size(), glm::quat(1, 0, 0, 0));
            outMeshes.back().mesh.skin = std::move(rig);
            // Shown as UsdSkel shows a skeleton without an animation: at its rest pose (Reset pose goes to the bind pose).
            poseImported(outMeshes.back().mesh, restPose(*o.skeleton));
        }
        if (hasPaintLayers(outMeshes.back().mesh)) sanitizePaintStack(outMeshes.back().mesh), compositePaintAll(outMeshes.back().mesh);
        // Sets come back when the mesh came from one prim and welding kept its vertices and triangles.
        Mesh& welded = outMeshes.back().mesh;
        if (o.meshPrims == 1 && !o.sets.empty() && welded.vertexCount() == o.m.vertexCount() &&
            welded.triangleCount() == o.m.triangleCount()) {
            auto list = std::make_shared<SelectionSetList>();
            for (auto& [name, data] : o.sets) {
                SelectionSet set;
                std::string error;
                if (list->find(name) < 0 && makeSelectionSet(name, data, uint32_t(welded.vertexCount()),
                                                             uint32_t(welded.triangleCount()), 0, set, error))
                    list->sets.push_back(std::make_shared<const SelectionSet>(std::move(set)));
            }
            if (!list->sets.empty()) welded.selectionSets = std::move(list);
        }
    }
    if (!skelWarnings.empty() && warnings) *warnings += (warnings->empty() ? "" : "; ") + skelWarnings;
    if (outMeshes.empty() && !splatsFound) {
        error = "No meshes or Gaussian splats found (references, payloads and binary .usdc layers are not supported yet)";
        return false;
    }
    outSplats = splatsFound ? std::move(cloud) : SplatCloud();
    return true;
}

} // namespace

std::string usdIdentifier(const std::string& text) {
    std::string out;
    for (unsigned char c : text) out += std::isalnum(c) ? char(c) : '_';
    if (out.empty() || std::isdigit(static_cast<unsigned char>(out[0]))) out = "_" + out;
    return out;
}

bool saveUsd(const std::string& path, const Mesh* mesh, const SplatCloud* splats, const std::string& name,
             std::string& error) {
    std::vector<MeshObjectRef> meshes;
    if (mesh && mesh->triangleCount() > 0) meshes.push_back({name, mesh});
    return saveUsd(path, meshes, splats, name, error);
}

bool saveUsd(const std::string& path, const std::vector<MeshObjectRef>& meshesIn, const SplatCloud* splats,
             const std::string& name, std::string& error, const MorphAnimation* animation) {
    std::vector<MeshObjectRef> meshes;
    std::vector<int> kept(meshesIn.size(), -1); // (instanceOf names an index of meshesIn)
    for (size_t i = 0; i < meshesIn.size(); ++i) {
        const auto& m = meshesIn[i];
        if (!m.mesh || m.mesh->triangleCount() == 0) continue;
        kept[i] = int(meshes.size());
        meshes.push_back(m);
        if (m.instanceOf >= 0) meshes.back().instanceOf = size_t(m.instanceOf) < i ? kept[size_t(m.instanceOf)] : -1;
    }
    const bool hasSplats = splats && !splats->empty();
    if (meshes.empty() && !hasSplats) {
        error = "Nothing to export";
        return false;
    }
    if (hasSplats) {
        if (std::string v = splats->validate(); !v.empty()) {
            error = v;
            return false;
        }
    }
    const std::string ext = lowerExtension(path);
    if (ext != ".usdz" && ext != ".usda" && ext != ".usd") {
        error = "USD export needs a .usda, .usd or .usdz file name";
        return false;
    }
    // Textures: PNGs inside a .usdz package, else beside the layer; asset paths are relative to the layer.
    std::vector<std::string> pngs = textureFileNames(path, meshes);
    for (size_t i = 0; i < meshes.size(); ++i)
        if (meshes[i].instanceOf >= 0) pngs[i].clear(); // (a linked copy uses the first one's material)
    // Material channel maps (PBR slots) per textured mesh, named after its colour PNG.
    std::vector<std::vector<PbrPng>> pbrPngs(meshes.size());
    std::vector<std::vector<std::pair<std::string, std::string>>> pbr(meshes.size());
    for (size_t i = 0; i < meshes.size(); ++i) {
        if (pngs[i].empty()) continue;
        if (!encodePbrPngs(*meshes[i].mesh, false, pngs[i], pbrPngs[i])) {
            error = "Cannot encode the material maps of " + meshes[i].name;
            return false;
        }
        for (const PbrPng& p : pbrPngs[i]) pbr[i].push_back({p.slot, p.name});
    }
    const std::string text = buildUsda(meshes, pngs, hasSplats ? splats : nullptr, name, animation, pbr);
    if (ext == ".usdz") {
        std::string inner = usdIdentifier(name.empty() ? "Sculpt" : name) + ".usda";
        std::vector<ZipEntry> entries = {{inner, std::vector<uint8_t>(text.begin(), text.end())}};
        for (size_t i = 0; i < meshes.size(); ++i) {
            if (pngs[i].empty()) continue;
            entries.push_back({pngs[i], {}});
            if (!encodeTexturePng(*meshes[i].mesh, entries.back().data)) {
                error = "Cannot encode the texture of " + meshes[i].name;
                return false;
            }
            for (const PbrPng& p : pbrPngs[i]) entries.push_back({p.name, p.png});
        }
        return writeStoredZip(path, entries, 64, error);
    }
    for (size_t i = 0; i < meshes.size(); ++i) {
        std::string pngPath;
        if (!pngs[i].empty() && !writeTextureBeside(path, pngs[i], *meshes[i].mesh, pngPath, error)) return false;
        if (!writePbrPngsBeside(path, pbrPngs[i], error)) return false;
    }
    std::ofstream f(fsPath(path), std::ios::binary);
    if (!f || !f.write(text.data(), std::streamsize(text.size()))) {
        error = "Cannot write " + path;
        return false;
    }
    return true;
}

namespace {

bool readUsdFile(const std::string& path, bool split, std::vector<MeshObject>& meshes, SplatCloud& splats,
                 std::string& error, std::string* warnings) {
    std::string text;
    if (lowerExtension(path) == ".usdz") {
        std::vector<ZipEntry> entries;
        if (!readStoredZip(path, entries, error)) return false;
        if (entries.empty()) {
            error = "The USDZ package is empty";
            return false;
        }
        text.assign(entries[0].data.begin(), entries[0].data.end());
    } else {
        std::ifstream f(fsPath(path), std::ios::binary);
        if (!f) {
            error = "Cannot open " + path;
            return false;
        }
        text.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    }
    if (text.rfind("PXR-USDC", 0) == 0) {
        error = "Binary USD (usdc) is not supported yet - save as .usda (e.g. usdcat in.usd -o out.usda)";
        return false;
    }
    if (text.rfind("#usda", 0) != 0) {
        error = path + " is not a text USD layer";
        return false;
    }
    return readUsdaText(text, split, meshes, splats, error, warnings);
}

} // namespace

bool loadUsd(const std::string& path, Mesh& mesh, SplatCloud& splats, std::string& error, std::string* warnings) {
    std::vector<MeshObject> meshes;
    if (!readUsdFile(path, false, meshes, splats, error, warnings)) return false;
    mesh = meshes.empty() ? Mesh() : std::move(meshes.front().mesh);
    return true;
}

bool loadUsd(const std::string& path, std::vector<MeshObject>& meshes, SplatCloud& splats, std::string& error,
             std::string* warnings) {
    return readUsdFile(path, true, meshes, splats, error, warnings);
}

} // namespace sf
