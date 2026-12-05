// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/AutoUv.h"

#include "core/Mesh.h"
#include "core/Texture.h"

#include <xatlas.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <memory>
#include <string>

namespace sf {

namespace {

struct ProgressState {
    const AutoUvProgress* fn = nullptr;
    std::atomic<bool> cancelled{false};
};

bool onProgress(xatlas::ProgressCategory category, int percent, void* user) {
    auto* s = static_cast<ProgressState*>(user);
    if (!s->fn || !*s->fn) return true;
    // Rough share of the time each stage takes.
    float from = 0.0f, span = 0.05f;
    switch (category) {
    case xatlas::ProgressCategory::AddMesh: from = 0.0f, span = 0.05f; break;
    case xatlas::ProgressCategory::ComputeCharts: from = 0.05f, span = 0.6f; break;
    case xatlas::ProgressCategory::PackCharts: from = 0.65f, span = 0.3f; break;
    case xatlas::ProgressCategory::BuildOutputMeshes: from = 0.95f, span = 0.05f; break;
    }
    if (!(*s->fn)(from + span * float(std::clamp(percent, 0, 100)) / 100.0f)) s->cancelled = true;
    return !s->cancelled;
}

// xatlas judges its input by absolute tolerances (colocal vertices, zero-area faces, chart planarity), so the same
// shape unwrapped well at one size and gave up, or came out in hundreds of needless slivers, at another: a clean sphere
// of radius 0.01 returned "no charts" at 89k triangles, and dense meshes in small scene units (members' 843k and 4.5M
// triangle meshes) did too. The positions go in scaled (by a power of two: exact, so the UVs are the ones the full-size
// mesh would give) to a bounding-box diagonal of about kDiagonal; UVs don't depend on the scale.
constexpr double kDiagonal = 1000.0;

// The positions xatlas is given: `positions` itself when its size is fine, else `scaled`, a copy.
const std::vector<glm::vec3>& xatlasPositions(const std::vector<glm::vec3>& positions, std::vector<glm::vec3>& scaled) {
    glm::vec3 lo(std::numeric_limits<float>::max()), hi(std::numeric_limits<float>::lowest());
    for (const glm::vec3& p : positions) {
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) continue;
        lo = glm::min(lo, p);
        hi = glm::max(hi, p);
    }
    const double diagonal = hi.x >= lo.x ? double(glm::length(glm::dvec3(hi) - glm::dvec3(lo))) : 0.0;
    if (!(diagonal > 0.0) || !std::isfinite(diagonal)) return positions;
    int exponent = 0;
    std::frexp(kDiagonal / diagonal, &exponent);
    const float factor = std::ldexp(1.0f, exponent - 1); // the power of two at or below kDiagonal / diagonal
    if (factor == 1.0f || !std::isfinite(factor) || factor == 0.0f) return positions;
    scaled.resize(positions.size());
    for (size_t i = 0; i < positions.size(); ++i) scaled[i] = positions[i] * factor;
    return scaled;
}

} // namespace

bool computeAutoUv(const std::vector<glm::vec3>& meshPositions, const std::vector<glm::uvec3>& triangles, int resolution,
                   AutoUvResult& out, std::string& error, const AutoUvProgress& progress) {
    out = AutoUvResult();
    if (meshPositions.empty() || triangles.empty()) {
        error = "There is no mesh to unwrap";
        return false;
    }
    std::vector<glm::vec3> scaledPositions;
    const std::vector<glm::vec3>& positions = xatlasPositions(meshPositions, scaledPositions);
    std::unique_ptr<xatlas::Atlas, void (*)(xatlas::Atlas*)> atlas(xatlas::Create(), xatlas::Destroy);
    ProgressState state;
    state.fn = &progress;
    xatlas::SetProgressCallback(atlas.get(), onProgress, &state);
    xatlas::MeshDecl decl;
    decl.vertexPositionData = positions.data();
    decl.vertexPositionStride = sizeof(glm::vec3);
    decl.vertexCount = uint32_t(positions.size());
    decl.indexData = triangles.data();
    decl.indexCount = uint32_t(triangles.size() * 3);
    decl.indexFormat = xatlas::IndexFormat::UInt32;
    const xatlas::AddMeshError added = xatlas::AddMesh(atlas.get(), decl, 1);
    if (added != xatlas::AddMeshError::Success) {
        error = std::string("Auto UV failed: ") + xatlas::StringForEnum(added);
        return false;
    }
    xatlas::AddMeshJoin(atlas.get());
    if (state.cancelled) {
        error = "Auto UV was cancelled";
        return false;
    }
    xatlas::ChartOptions charts;
    // Charts of at most about kChartFaces triangles (by area): flattening a chart costs more than linearly in its
    // size, so a dense, smooth sculpt cut into a few huge charts took minutes (a 1.3M-triangle sphere: about
    // 8 minutes; 16 s with the cap). Detailed sculpts get smaller charts than that anyway.
    constexpr double kChartFaces = 4000.0;
    if (double(triangles.size()) > kChartFaces) {
        double area = 0.0;
        for (const glm::uvec3& t : triangles)
            area += 0.5 * double(glm::length(glm::cross(positions[t.y] - positions[t.x], positions[t.z] - positions[t.x])));
        charts.maxChartArea = float(area * kChartFaces / double(triangles.size()));
    }
    xatlas::PackOptions pack;
    pack.resolution = uint32_t(std::clamp(resolution, 256, 8192));
    pack.padding = uint32_t(kTextureGutter); // the painter pads islands by this much
    pack.bilinear = true;
    pack.blockAlign = true; // faster packing on big meshes
    xatlas::Generate(atlas.get(), charts, pack);
    if (state.cancelled) {
        error = "Auto UV was cancelled";
        return false;
    }
    if (atlas->meshCount != 1 || atlas->width == 0 || atlas->height == 0) {
        error = "Auto UV produced no charts (" + std::to_string(triangles.size()) + " triangles)";
        return false;
    }
    const xatlas::Mesh& m = atlas->meshes[0];
    if (m.indexCount != triangles.size() * 3) {
        error = "Auto UV changed the triangle count";
        return false;
    }
    const float sx = 1.0f / float(atlas->width), sy = 1.0f / float(atlas->height);
    out.uvs.resize(m.indexCount);
    for (uint32_t i = 0; i < m.indexCount; ++i) {
        const xatlas::Vertex& v = m.vertexArray[m.indexArray[i]];
        out.uvs[i] = glm::clamp(glm::vec2(v.uv[0] * sx, v.uv[1] * sy), glm::vec2(0.0f), glm::vec2(1.0f));
    }
    out.charts = int(m.chartCount);
    return true;
}

bool computeAutoCharts(const std::vector<glm::vec3>& meshPositions, const std::vector<glm::uvec3>& triangles,
                       std::vector<uint32_t>& chartOfTriangle, int& charts, std::string& error) {
    chartOfTriangle.assign(triangles.size(), 0);
    charts = 0;
    if (meshPositions.empty() || triangles.empty()) {
        error = "There is no mesh to cut into charts";
        return false;
    }
    std::vector<glm::vec3> scaledPositions;
    const std::vector<glm::vec3>& positions = xatlasPositions(meshPositions, scaledPositions);
    std::unique_ptr<xatlas::Atlas, void (*)(xatlas::Atlas*)> atlas(xatlas::Create(), xatlas::Destroy);
    xatlas::MeshDecl decl;
    decl.vertexPositionData = positions.data();
    decl.vertexPositionStride = sizeof(glm::vec3);
    decl.vertexCount = uint32_t(positions.size());
    decl.indexData = triangles.data();
    decl.indexCount = uint32_t(triangles.size() * 3);
    decl.indexFormat = xatlas::IndexFormat::UInt32;
    if (xatlas::AddMesh(atlas.get(), decl, 1) != xatlas::AddMeshError::Success) {
        error = "Couldn't cut the piece into charts";
        return false;
    }
    xatlas::AddMeshJoin(atlas.get());
    xatlas::ChartOptions options;
    xatlas::PackOptions pack;
    pack.resolution = 256; // (only the charts matter)
    pack.padding = 0;
    pack.blockAlign = true;
    xatlas::Generate(atlas.get(), options, pack);
    if (atlas->meshCount != 1) {
        error = "Couldn't cut the piece into charts";
        return false;
    }
    const xatlas::Mesh& m = atlas->meshes[0];
    for (uint32_t c = 0; c < m.chartCount; ++c)
        for (uint32_t k = 0; k < m.chartArray[c].faceCount; ++k) {
            const uint32_t f = m.chartArray[c].faceArray[k];
            if (f < chartOfTriangle.size()) chartOfTriangle[f] = c;
        }
    charts = int(m.chartCount);
    return true;
}

bool computeAutoUv(const Mesh& mesh, AutoUvResult& out, std::string& error, const AutoUvProgress& progress) {
    const int res = mesh.texture ? std::max(mesh.texture->width, mesh.texture->height) : kDefaultTextureSize;
    return computeAutoUv(mesh.positions, mesh.triangles, res, out, error, progress);
}

} // namespace sf
