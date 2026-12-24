// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Automatic UV unwrapping (UV > Auto UV) with xatlas (third_party/xatlas, MIT):
// cuts the surface into charts, flattens each one and packs them into the
// 0..1 square with room for the texture painter's island padding, so texture
// painting works on any sculpt. Slow on big meshes (it can take minutes on
// millions of triangles), so the app runs it on a worker thread.
#pragma once

#include <glm/glm.hpp>

#include <atomic>
#include <functional>
#include <string>
#include <vector>

namespace sf {

class Mesh;

// What an unwrap is doing, in order.
enum class AutoUvStage { Reading, Cutting, Growing, Merging, Flattening, Packing, Quads };
// "Cutting into islands", ... (English: the app translates it).
const char* autoUvStageName(AutoUvStage stage);

// Fraction 0..1 of the whole job (never goes back); return false to cancel. Called at least every few tenths of a second
// whatever the mesh, one call at a time, possibly from xatlas' worker threads.
using AutoUvProgress = std::function<bool(float fraction)>;

// A noisy scan can cut into so many islands that the unwrap runs for hours: Auto UV itself (the uv_auto command and the
// panel's button) stops after this many seconds. Not the unwraps inside other operations (a texture carried over a
// remesh or a Part merge, export): those go on without their texture if the unwrap stops. (A test sets a tiny one.)
inline double autoUvTimeLimit = 600.0;
inline constexpr const char* kAutoUvTooDetailed =
    "Auto UV stopped: this mesh is too detailed for it at this size. Nothing was lost, the mesh and its UVs are as before. Next: decimate a copy, unwrap that, and bake the detail onto it.";

struct AutoUvResult {
    std::vector<glm::vec2> uvs; // per triangle corner (Mesh::uvs layout), all in [0, 1]
    int charts = 0;
    int splitQuads = 0; // quad pairs (the `quadMates` of computeAutoUv) still cut along their diagonal: 0 is the goal
    bool timedOut = false; // failed because it reached the time limit
};

// Unwraps `positions` / `triangles` for a `resolution` x `resolution` texture. False with `error` set on
// failure, cancel or after `timeLimit` seconds (0: no limit). With `mcp`, under an MCP call (core/OpControl.h) it
// reports its progress there and obeys its cancel. `stage` (optional) holds the stage it is in, set before `progress`
// is called. `quadMates` (empty, or per triangle the triangle it forms a quad with, ~0u for none: see
// autoUvQuadMates) keeps every quad's two triangles in one island, so each quad keeps one UV per corner and
// the exporters still write it as a quad; a pair that can't be kept whole is counted in splitQuads.
bool computeAutoUv(const std::vector<glm::vec3>& positions, const std::vector<glm::uvec3>& triangles, int resolution,
                   AutoUvResult& out, std::string& error, const AutoUvProgress& progress = {},
                   const std::vector<uint32_t>& quadMates = {}, double timeLimit = 0.0,
                   std::atomic<AutoUvStage>* stage = nullptr, bool mcp = false);
// The quad pairs of `mesh` as computeAutoUv takes them (what the exporters write as quads), or empty without quads.
std::vector<uint32_t> autoUvQuadMates(const Mesh& mesh);
// Only the charts xatlas would cut `triangles` into (per triangle, 0 .. charts - 1), for the UV Editor's unwrap of
// pieces too tangled to cut into a disk by itself (core/UvUnwrap.cpp). False with `error` on failure.
bool computeAutoCharts(const std::vector<glm::vec3>& positions, const std::vector<glm::uvec3>& triangles,
                       std::vector<uint32_t>& chartOfTriangle, int& charts, std::string& error);
// The same for a mesh (its texture size, or 2048 without one).
bool computeAutoUv(const Mesh& mesh, AutoUvResult& out, std::string& error, const AutoUvProgress& progress = {});

} // namespace sf
