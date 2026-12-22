// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/GnmShared.h"

#include "core/Multires.h"
#include "core/Project.h"
#include "core/Utf8Path.h"

#include <stb_image.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <memory>

namespace sf {

std::vector<uint8_t> gnmInflate(const uint8_t* data, size_t size, const char* magic) {
    int len = 0;
    std::unique_ptr<char, decltype(&std::free)> raw(
        size > 0 && size < (1u << 30) ? stbi_zlib_decode_malloc(reinterpret_cast<const char*>(data), int(size), &len)
                                      : nullptr,
        &std::free);
    if (!raw || len <= 8 || std::memcmp(raw.get(), magic, 8) != 0) return {};
    return {raw.get(), raw.get() + len};
}

bool readGnmParts(GnmReader& r, uint32_t count, uint32_t vertices, uint32_t quads, std::vector<GnmPart>& out) {
    uint32_t nextVertex = 0, nextQuad = 0;
    for (uint32_t i = 0; i < count && r.ok; ++i) {
        GnmPart p;
        p.name = r.name();
        p.firstVertex = r.get<uint32_t>();
        p.vertexCount = r.get<uint32_t>();
        p.firstQuad = r.get<uint32_t>();
        p.quadCount = r.get<uint32_t>();
        if (p.firstVertex != nextVertex || p.firstQuad != nextQuad || p.vertexCount == 0 || p.quadCount == 0 ||
            p.vertexCount > vertices - p.firstVertex || p.quadCount > quads - p.firstQuad)
            r.ok = false;
        nextVertex += p.vertexCount;
        nextQuad += p.quadCount;
        out.push_back(std::move(p));
    }
    return r.ok && nextVertex == vertices && nextQuad == quads;
}

bool gnmQuadInPart(const std::vector<GnmPart>& parts, size_t q, const glm::uvec4& f) {
    const auto part = std::find_if(parts.begin(), parts.end(), [&](const GnmPart& p) {
        return q >= p.firstQuad && q < p.firstQuad + p.quadCount;
    });
    if (part == parts.end()) return false;
    for (int c = 0; c < 4; ++c)
        if (f[c] < part->firstVertex || f[c] >= part->firstVertex + part->vertexCount) return false;
    return true;
}

Mesh gnmPartMesh(const GnmPart& part, const std::vector<glm::vec3>& all, const std::vector<glm::uvec4>& quads,
                 const std::vector<glm::vec2>& quadUvs, const std::vector<glm::vec3>& colors) {
    Mesh m;
    m.positions.assign(all.begin() + part.firstVertex, all.begin() + part.firstVertex + part.vertexCount);
    m.triangles.reserve(size_t(part.quadCount) * 2);
    m.uvs.reserve(size_t(part.quadCount) * 6);
    for (uint32_t q = part.firstQuad; q < part.firstQuad + part.quadCount; ++q) {
        const glm::uvec4 f = quads[q] - glm::uvec4(part.firstVertex);
        const glm::vec2* uv = &quadUvs[size_t(q) * 4];
        const uint32_t t = uint32_t(m.triangles.size());
        m.triangles.push_back({f.x, f.y, f.z}); // (a,b,c) + (a,c,d), paired as one quad (as OBJ import does)
        m.triangles.push_back({f.x, f.z, f.w});
        m.uvs.insert(m.uvs.end(), {uv[0], uv[1], uv[2], uv[0], uv[2], uv[3]});
        m.pairQuad(t, t + 1);
    }
    m.colors.assign(colors.begin() + part.firstVertex, colors.begin() + part.firstVertex + part.vertexCount);
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

bool isGnmScene(const Document& doc, const std::vector<GnmPart>& parts) {
    if (doc.partCount() != int(parts.size())) return false;
    for (int i = 0; i < doc.partCount(); ++i) {
        const Mesh& m = doc.partMesh(i);
        const GnmPart& p = parts[size_t(i)];
        if (doc.parts[size_t(i)].name != p.name || m.vertexCount() != p.vertexCount ||
            m.triangleCount() != size_t(p.quadCount) * 2 || !m.layers.empty() || subdivLevelCount(m) > 0)
            return false;
    }
    return true;
}

void setGnmPartPositions(Document& doc, int i, const GnmPart& part, const std::vector<glm::vec3>& all) {
    Mesh& m = doc.partMesh(i);
    std::copy(all.begin() + part.firstVertex, all.begin() + part.firstVertex + part.vertexCount, m.positions.begin());
    std::vector<uint32_t> verts(part.vertexCount);
    for (uint32_t v = 0; v < part.vertexCount; ++v) verts[v] = v;
    m.updateNormals(verts); // (also marks them for the GPU)
    if (doc.checkedOut(i)) doc.bvhDirty = true;
    else doc.parts[size_t(i)].data->bvhDirty = true;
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

bool isGnmStarter(const std::string& dir, const std::string& path, const char* id) {
    if (dir.empty() || path.empty()) return false;
    const std::filesystem::path p = pathFromUtf8(path);
    return p.parent_path().lexically_normal() == pathFromUtf8(dir).lexically_normal() &&
           pathToUtf8(p.filename()) == std::string(id) + kProjectExtension;
}

} // namespace sf
