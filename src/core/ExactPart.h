// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Exact Parts: a short text (a "recipe") becomes an exact, watertight hard-surface mesh. The modelling engine is Sculta
// (github.com/wrong-nebula/sculta, MIT), one WebAssembly file pinned in cmake/Fetch.cmake and shipped inside the app.
// It runs in wasmtime, in an engine of its own beside core/Plugin.h (whose rules for .sfplugin files are not touched):
//   - only this one file, known by its SHA-256; anything else is refused. It imports nothing: no files, no network,
//     no clock, no environment;
//   - every run is a fresh instance with a memory cap, a wall clock and a cancel flag, and explicit bounds checks;
//   - a recipe is data, at most 64 KB. Opening a project never runs one (the saved mesh is shown);
//   - what comes out is treated as hostile: counts and addresses checked in 64 bits, finite numbers, indices in range.
// Nothing compiled is written to disk. Compiling takes a second or two: exactPartsPrepare() on a worker when the panel
// is first opened, never at app start. None of these functions may be called on the UI thread.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

namespace sf {

constexpr const char* kExactPartsName = "Sculta Parts"; // what people read, everywhere: change it here only
// The credit, where the panel, About and the guide show it (tests/test_part_recipes.cpp holds them to it).
constexpr const char* kExactPartsCredit = "Powered by Sculta, an open-source project by wrong-nebula (MIT)";
constexpr const char* kExactPartsCreditUrl = "https://github.com/wrong-nebula/sculta";
constexpr const char* kExactPartsCreditNote = "Sculta is a separate project; it doesn't make or endorse SculptForge.";
constexpr size_t kMaxExactPartRecipe = 64 * 1024;
constexpr uint32_t kMaxExactPartTriangles = 2000000; // out of the sandbox
constexpr uint32_t kMaxWorkedPartTriangles = 60000;   // into and out of splitExactPart, which no clock or Cancel stops
constexpr float kMaxExactPartCoordinate = 1e6f; // millimetres

struct ExactPartLimits {
    uint64_t memoryBytes = 512ull << 20;
    double seconds = 5.0;
};

enum class ExactPartFailure {
    None,
    NoRuntime, // this build has no sandbox (or no engine file)
    Damaged,   // the engine file isn't the one we ship, or won't start
    BadRecipe, // too long, or the engine refused it (its message says where)
    Timeout,
    Cancelled,
    Crashed,   // a trap, or past the memory cap
    BadOutput, // the mesh breaks the rules
};

// Metres and Y up, as every mesh in the app (recipes are written in millimetres, Z up).
struct ExactPartMesh {
    std::vector<glm::vec3> positions;
    std::vector<glm::uvec3> triangles;
};

bool exactPartsAvailable();
// Compiles the engine once per session; later calls return at once.
bool exactPartsPrepare(std::string& error);

// `out` is changed only on success. `cancel` may be set from any thread.
ExactPartFailure buildExactPart(const std::string& recipe, ExactPartMesh& out, std::string& error,
                                const std::atomic<bool>* cancel = nullptr, const ExactPartLimits& limits = {});

// The mesh reader on its own: u32 vertices, u32 indices, then f32 x3 and u32 (little-endian, millimetres, Z up).
bool readExactPartMesh(const uint8_t* data, size_t size, ExactPartMesh& out, std::string& error);

// An even spacing for a part: a fortieth of its longest side, wider when that would take far more triangles than its shape needs.
float evenPartEdge(const ExactPartMesh& mesh);

// Splits a watertight part evenly so it can be sculpted: no edge longer than `maxEdge` (metres). Flat faces stay flat and hard
// edges hard; on round surfaces (faces meeting at under 20 degrees) new points go on the curve. Stops at maxTriangles.
// `bevel` (metres, 0 = none): a two-step bevel of that width on every hard edge, so it shades crisp; narrower where the shape is.
// Checked going in and coming out: at most kMaxWorkedPartTriangles, finite, not too far out, indices in range.
// False, and nothing changed, when they don't hold or the mesh isn't closed (every edge shared by exactly two triangles).
bool splitExactPart(ExactPartMesh& mesh, float maxEdge, uint32_t maxTriangles = kMaxWorkedPartTriangles, float bevel = 0.0f);

// Tests only: the same host with another module (one that loops for ever, to prove the clock and Cancel).
void forgetExactPartsForTest(); // as in a session that hasn't compiled the engine yet
ExactPartFailure buildExactPartWithModuleForTest(const std::vector<uint8_t>& wasm, const std::string& recipe, ExactPartMesh& out,
                                                 std::string& error, const std::atomic<bool>* cancel, const ExactPartLimits& limits);

} // namespace sf
