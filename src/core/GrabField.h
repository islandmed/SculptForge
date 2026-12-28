// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A Move grab's weights for the graphics card. The grab fixes every vertex's weight at the press (Sculptor::beginGrab, with every
// option in it: Connected only, Front faces only, Auto-masking, the mask, ...), so the card can draw the whole drag from the
// mesh it holds and one vector: vertex v stands at x + sum over its entries of weight * (copy's matrix * drag), and its normal follows
// from the weights' slopes (grabFieldNormal). The mesh itself moves once, when the pen lifts (App::LiveMove).
// Renderer.cpp's vertex shader reads the same words: keep the two in step.
#pragma once

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace sf {

struct GrabField {
    static constexpr uint32_t kCountBits = 6, kMaxEntries = (1u << kCountBits) - 1; // entries of one vertex
    static constexpr size_t kMaxCopies = 64;                                        // symmetry copies (the shader's uniform array)

    // Per mesh vertex: its first entry << kCountBits | how many; 0: the drag leaves its position and normal alone.
    std::vector<uint32_t> code;
    // Two words an entry. First: weight (0..1, 20 bits) | copy << 20 (8 bits) | the slope's size, low 4 bits. Second: the slope's direction
    // (octahedral, 11 + 11 bits) | the size's high 10 bits. The size is slope * radius on a log scale (0: none).
    std::vector<uint32_t> words;
    std::vector<glm::mat3> copies; // the drag's matrix for each copy
    std::vector<uint32_t> verts;   // the vertices with a code, ascending
    float radius = 0.0f;

    // A big grab shaped by its falloff alone needs no list: `formula`, and a point's weights come from where it stands (grabFormula): each
    // copy's falloff round its centre, copies that overlap sharing as Sculptor::beginGrab has them share. `code`, `words`, `verts` stay empty.
    // (Only on big grabs: the points just past the rim turn a hair with their neighbours, which the formula leaves out: under 0.1 degrees there.)
    static constexpr size_t kFormulaFrom = 262144; // points a copy
    size_t formulaFrom = kFormulaFrom;             // (tests: smaller)
    bool formula = false;
    std::vector<glm::vec3> centers;
    float scale = 1.0f, power = 1.0f; // the grab's strength; the falloff's exponent (brushFalloff's focal)

    void clear(); // (keeps `code` all zero and allocated)
};

struct GrabEntry {
    float weight = 0.0f;
    uint32_t copy = 0;
    glm::vec3 slope{0.0f}; // of the weight over the surface, times the radius
};
void packGrabEntry(const GrabEntry& e, uint32_t out[2]);
GrabEntry unpackGrabEntry(uint32_t a, uint32_t b);

// The formula's weights at x: fn(copy, weight, its gradient times the radius).
void grabFormula(const GrabField& f, const glm::vec3& x, const std::function<void(uint32_t, float, const glm::vec3&)>& fn);

// Where the card draws a vertex at x (at the press) with normal n once the drag is `delta` (the shader's arithmetic).
glm::vec3 grabFieldPosition(const GrabField& f, uint32_t v, const glm::vec3& x, const glm::vec3& delta);
glm::vec3 grabFieldNormal(const GrabField& f, uint32_t v, const glm::vec3& x, const glm::vec3& n, const glm::vec3& delta);

// The same table for an elastic drag (Sculptor::elasticField), read the other way round: a point without an entry goes with the whole field; an entry
// of kEveryCopy holds for each copy, one of a copy for that alone. `slope` comes back per length, as elasticStep takes it.
constexpr uint32_t kEveryCopy = 255;
float elasticFieldWeight(const GrabField& f, uint32_t v, uint32_t copy, glm::vec3& slope);

} // namespace sf
