// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Texture projection: how a material set's images (core/MaterialSet.h) land on a surface that has no UVs of its own.
//
// Triplanar projection in the Part's object space: the images are projected along the three axes and blended by how
// much the surface normal faces each (weights |n|^sharpness, normalised). The mirrored sides of each axis flip their
// U so the images read the same way round; the planes' normals are reoriented ("whiteout" blending: the sampled
// tangent-space normal's slope added to the surface normal's other two components, and the blended result renormalised)
// so a normal map stays correct on every side; rotation turns every plane's UVs. The GPU shader (render/Renderer.cpp,
// MATSET) and sampleTriplanar below are the same arithmetic, so the bake (a Fill layer with a FillProjection) matches
// the view, and a test compares the shader's pixels with this function.
//
// Planar, spherical and cylindrical projections are named for later; only Triplanar is implemented.
#pragma once

#include "core/MaterialSet.h"
#include "core/Mesh.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>

namespace sf {

enum class ProjectionKind : uint8_t { Triplanar, Planar, Spherical, Cylindrical };
const char* projectionKindId(ProjectionKind k); // "triplanar", "planar", "spherical", "cylindrical"
bool parseProjectionKind(const std::string& text, ProjectionKind& out);

// What a projection gives at one surface point: the material as the PBR view shades it.
struct ProjectedMaterial {
    glm::vec3 color{1.0f};   // linear RGB
    float roughness = 0.5f;
    float metallic = 0.0f;
    float ao = 1.0f;
    float opacity = 1.0f;
    glm::vec3 normal{0, 0, 1}; // in the space of `position` / `normal` given (object space), unit
    glm::vec3 emissive{0.0f};  // linear RGB
};

// The three planes' UVs (in tiles) and blend weights at object-space point `p` with unit normal `n`, as the shader
// computes them: uv[0] is the X plane (zy), uv[1] the Y plane (xz), uv[2] the Z plane (xy); `sign` the axis signs the
// planes were flipped by. Shared by the sampler and the shader's test.
struct TriplanarCoords {
    glm::vec2 uv[3];
    glm::vec3 weight;
    glm::vec3 sign;
};
TriplanarCoords triplanarCoords(const TriplanarParams& params, const glm::vec3& p, const glm::vec3& n);

// Samples `planes` by triplanar projection at mesh-space point `p` with unit surface normal `n` (bilinear at the
// finest level, as the GPU samples up close). `n` must be unit; the result's normal is unit, in mesh space. With `frame`
// (the Part's own frame, Mesh::frame: a whole-Part move, turn or scale carries it) the projection happens in that
// frame: local = axes^T (p - origin) / scale, so the material follows the Part; null = the identity frame.
ProjectedMaterial sampleTriplanar(const MaterialSetPlanes& planes, const TriplanarParams& params, const glm::vec3& p,
                                  const glm::vec3& n, const PartFrame* frame = nullptr);
// The matrix of that frame's local coordinates (p_local = m * p), for the shader.
glm::mat4 projectionLocalMatrix(const PartFrame& frame);

// The object-space normal `n` as a tangent-space normal for a texel whose surface frame is (tangent, bitangent, geometric
// normal), the frame the Normal channel is read back with (render/Renderer.cpp NORMALMAP: n = tn.x T + tn.y B + tn.z N).
glm::vec3 toTangentSpace(const glm::vec3& n, const glm::vec3& tangent, const glm::vec3& bitangent, const glm::vec3& normal);

} // namespace sf
