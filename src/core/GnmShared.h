// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What the Parametric Head (core/GnmHead.h) and the Parametric Body (core/GnmBody.h) share: reading their baked files,
// turning a run of the model into a quad mesh Part, and the live reshape of an unsculpted scene.
#pragma once

#include "core/Document.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace sf {

// A Part: consecutive runs of the model's vertices and quads.
struct GnmPart {
    std::string name;
    uint32_t firstVertex = 0, vertexCount = 0, firstQuad = 0, quadCount = 0;
};

// A bounds-checked little-endian reader: after the first overrun `ok` is false and every value is zero.
struct GnmReader {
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

// Inflates a baked file (zlib) that must start with the 8 bytes `magic`; empty on anything else.
std::vector<uint8_t> gnmInflate(const uint8_t* data, size_t size, const char* magic);
// Reads `count` Parts; false unless they are consecutive runs covering exactly `vertices` and `quads`.
bool readGnmParts(GnmReader& r, uint32_t count, uint32_t vertices, uint32_t quads, std::vector<GnmPart>& out);
// Whether quad `q`'s four corners lie inside its own Part.
bool gnmQuadInPart(const std::vector<GnmPart>& parts, size_t q, const glm::uvec4& f);
// Adds weight * scale * data to every position (data planar: x of every vertex, then y, then z).
template <class T> void addGnmComponent(std::vector<glm::vec3>& out, float scaledWeight, const T* data) {
    const size_t nv = out.size();
    const T* x = data;
    const T* y = x + nv;
    const T* z = y + nv;
    for (size_t v = 0; v < nv; ++v) out[v] += scaledWeight * glm::vec3(float(x[v]), float(y[v]), float(z[v]));
}
// The Part `part` of a model at `all` (the model's positions) as a quad mesh with UVs and colours.
Mesh gnmPartMesh(const GnmPart& part, const std::vector<glm::vec3>& all, const std::vector<glm::uvec4>& quads,
                 const std::vector<glm::vec2>& quadUvs, const std::vector<glm::vec3>& colors);
// Whether the scene's Parts are still `parts` (by name and vertex count, no sculpt layers, no subdivision levels).
bool isGnmScene(const Document& doc, const std::vector<GnmPart>& parts);
// Writes the model's positions into Part `i` of such a scene and updates its normals.
void setGnmPartPositions(Document& doc, int i, const GnmPart& part, const std::vector<glm::vec3>& all);
// "0.5, -1, 2" -> {0.5, -1, 2} (commas or spaces; empty = none). False on anything that isn't a number.
bool parseGnmParamList(const std::string& text, std::vector<float>& out);
// `dir`/`id`.sfproj: whether `path` is that Library starter tile.
bool isGnmStarter(const std::string& dir, const std::string& path, const char* id);

} // namespace sf
